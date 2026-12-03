/**
 * fluxipc_sock.c – Unix domain socket transport
 *
 * Listener setup plus the per-connection request processor used by the unified
 * event loop (fluxipc_conn.c), and the client-side call helpers.
 *
 * Wire protocol (see fluxipc_internal.h):
 *   request  = fluxipc_req_hdr_t + path[path_len] + argv[arg_len]
 *   response = fluxipc_resp_hdr_t + payload[data_len]
 */

#include "fluxipc_internal.h"

#include <sys/socket.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>

#define IPC_OUT_CAP (64 * 1024)

/* CALL_JSON envelope composer (defined near the end of this file). */
static size_t json_envelope(char *buf, size_t cap, int rc,
                            const char *payload, size_t plen);

/* ─── Client-side blocking timeout ──────────────────────────────────────────
 *
 * The client uses a blocking socket; without a cap a wedged / malicious
 * server could hang connect()-less reads forever.  FLUXIPC_CALL_TIMEOUT_MS
 * overrides the default (milliseconds, 1..3600000).
 */
#define FLUXIPC_CALL_TIMEOUT_MS_DEFAULT 5000

static int call_timeout_ms(void)
{
    const char *env = getenv("FLUXIPC_CALL_TIMEOUT_MS");
    if (env && env[0]) {
        long v = atol(env);
        if (v > 0 && v <= 3600000) return (int)v;
    }
    return FLUXIPC_CALL_TIMEOUT_MS_DEFAULT;
}

static void apply_client_timeouts(int fd)
{
    int            ms = call_timeout_ms();
    struct timeval tv = { .tv_sec = ms / 1000,
                          .tv_usec = (ms % 1000) * 1000 };
    (void)setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    (void)setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
}

/** Map an EAGAIN-style timeout errno from the blocking path to -ETIMEDOUT. */
static int norm_timeout(int rc)
{
    return (rc == -EAGAIN || rc == -EWOULDBLOCK) ? -ETIMEDOUT : rc;
}

static int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return -errno;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0 ? -errno : 0;
}

/* ─── Server listener ─────────────────────────────────────────────────────── */

int sock_server_create(fluxipc_ctx_t *ctx)
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation"
    snprintf(ctx->sock_path, sizeof(ctx->sock_path),
             "%s/%s.sock", ctx->run_dir, ctx->prog_name);
#pragma GCC diagnostic pop

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    size_t slen = strlen(ctx->sock_path);
    if (slen >= sizeof(addr.sun_path)) {
        ctx->sock_path[0] = '\0';
        return -ENAMETOOLONG;
    }
    memcpy(addr.sun_path, ctx->sock_path, slen + 1);

    unlink(ctx->sock_path);

    ctx->server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (ctx->server_fd < 0) {
        int e = errno;
        perror("fluxipc: socket");
        return -e;
    }

    if (bind(ctx->server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        int e = errno;
        perror("fluxipc: bind");
        close(ctx->server_fd); ctx->server_fd = -1;
        return -e;
    }
    chmod(ctx->sock_path, 0666);

    if (listen(ctx->server_fd, 32) < 0) {
        int e = errno;
        perror("fluxipc: listen");
        close(ctx->server_fd); ctx->server_fd = -1;
        return -e;
    }
    int nrc = set_nonblocking(ctx->server_fd);
    if (nrc < 0) {
        close(ctx->server_fd); ctx->server_fd = -1;
        return nrc;
    }
    return 0;
}

void sock_server_close(fluxipc_ctx_t *ctx)
{
    if (ctx->server_fd >= 0) { close(ctx->server_fd); ctx->server_fd = -1; }
    if (ctx->sock_path[0]) { unlink(ctx->sock_path); ctx->sock_path[0] = '\0'; }
}

/* ─── Per-connection request processor ────────────────────────────────────── */

static int send_unix_response(fluxipc_conn_t *c, int32_t status,
                              const void *data, size_t len)
{
    if (len > UINT32_MAX || len > SIZE_MAX - sizeof(fluxipc_resp_hdr_t))
        return -1;

    fluxipc_resp_hdr_t h = {
        .magic    = FLUXIPC_PROTO_MAGIC,
        .status   = status,
        .data_len = (uint32_t)len,
    };
    size_t total = sizeof(h) + len;
    char *buf = malloc(total);
    if (!buf) return -1;
    memcpy(buf, &h, sizeof(h));
    if (len) memcpy(buf + sizeof(h), data, len);
    return conn_respond(c, buf, total);
}

int sock_conn_process(fluxipc_ctx_t *ctx, fluxipc_conn_t *c)
{
    if (c->rlen < sizeof(fluxipc_req_hdr_t)) return 0;

    fluxipc_req_hdr_t h;
    memcpy(&h, c->rbuf, sizeof(h));
    if (h.magic != FLUXIPC_PROTO_MAGIC) return -1;
    if (h.path_len >= FLUXIPC_PATH_MAX) return -1;

    size_t total = sizeof(h) + h.path_len + h.arg_len;
    if (total > FLUXIPC_RBUF_MAX) return -1;
    if (c->rlen < total) return 0;

    /* ── FLUXIPC_OP_LIST: whole leaf manifest (text) ── */
    if (h.op == FLUXIPC_OP_LIST) {
        size_t mlen = 0;
        char *body = fluxipc_build_manifest(ctx->root, &mlen);
        if (!body) return -1;
        int r = send_unix_response(c, 0, body, mlen);
        free(body);
        return r < 0 ? -1 : 1;
    }

    int want_json = 0;
    if (h.op == FLUXIPC_OP_CALL_JSON) {
        want_json = 1;                      /* additive JSON-twin dispatch */
    } else if (h.op != FLUXIPC_OP_CALL) {
        return -1;                          /* unknown op → old servers too */
    }

    const char *raw_path = c->rbuf + sizeof(h);
    if (memchr(raw_path, '\0', h.path_len) != NULL) return -1;

    char path[FLUXIPC_PATH_MAX];
    memcpy(path, raw_path, h.path_len);
    path[h.path_len] = '\0';

    char *argv[FLUXIPC_MAX_ARGS];
    int   argc = 0;
    const char *p   = c->rbuf + sizeof(h) + h.path_len;
    const char *end = p + h.arg_len;
    while (p < end && argc < FLUXIPC_MAX_ARGS) {
        const char *nul = memchr(p, '\0', (size_t)(end - p));
        if (!nul) return -1;
        argv[argc++] = (char *)p;
        p = nul + 1;
    }

    /* ── FLUXIPC_OP_CALL: invoke the leaf's IPC handler ── */
    if (!ctx->ipc_out) {
        ctx->ipc_out = malloc(IPC_OUT_CAP);
        if (!ctx->ipc_out) return -1;
    }
    size_t out_len = 0;
    int rc = want_json
        ? fluxipc_dispatch_ipc_json(ctx, path, argc, argv,
                                    ctx->ipc_out, IPC_OUT_CAP, &out_len)
        : fluxipc_dispatch_ipc(ctx, path, argc, argv,
                               ctx->ipc_out, IPC_OUT_CAP, &out_len);
    if (rc < 0) out_len = 0;

    /* op=3 wraps every outcome into the JSON envelope so the body alone
     * carries status, error reason and payload for non-C consumers:
     *   {"status":<rc>,"error":<msg|null>,"data":<twin output|null>} */
    if (want_json) {
        size_t env = json_envelope(ctx->ipc_out, IPC_OUT_CAP, rc,
                                   rc == 0 ? ctx->ipc_out : NULL, out_len);
        if (env == 0) {
            /* payload did not fit the envelope: report -ENOSPC instead */
            rc  = -ENOSPC;
            env = json_envelope(ctx->ipc_out, IPC_OUT_CAP, rc, NULL, 0);
        }
        out_len = env;
    }

    int r = send_unix_response(c, rc, ctx->ipc_out, out_len);
    return r < 0 ? -1 : 1;
}

/* ─── CALL_JSON envelope ──────────────────────────────────────────────────── */

/**
 * Wrap a CALL_JSON result into the wire envelope
 *   {"status":<rc>,"error":<strerror|null>,"data":<payload|null>}
 * composed in place: @p payload (pre-serialized JSON already sitting at the
 * start of @p buf) is shifted right behind the envelope head.
 *
 * @return body length, or 0 if it does not fit (caller reports -ENOSPC).
 */
static size_t json_envelope(char *buf, size_t cap, int rc,
                            const char *payload, size_t plen)
{
    char head[256];
    fluxipc_json_t j;
    fluxipc_json_begin(&j, head, sizeof(head));
    fluxipc_json_obj_begin(&j);
    fluxipc_json_kv_int (&j, "status", rc);
    fluxipc_json_kv_str  (&j, "error", rc == 0 ? NULL : strerror(-rc));
    fluxipc_json_key     (&j, "data");          /* value appended below */
    if (j.failed) return 0;
    size_t head_len = (size_t)(j.p - head);

    if (!payload || plen == 0) {                /* error / empty: data:null */
        if (head_len + 5 > cap) return 0;
        memcpy(buf, head, head_len);
        memcpy(buf + head_len, "null}", 5);
        return head_len + 5;
    }

    if (head_len + plen + 1 > cap) return 0;    /* payload + '}' does not fit */
    memmove(buf + head_len, payload, plen);
    memcpy(buf, head, head_len);
    buf[head_len + plen] = '}';
    return head_len + plen + 1;
}

/* ─── Client helpers ──────────────────────────────────────────────────────── */

static int send_iov_all(int fd, struct iovec *iov, int iovcnt)
{
    while (iovcnt > 0) {
        struct msghdr msg = {
            .msg_iov    = iov,
            .msg_iovlen = (size_t)iovcnt,
        };
        ssize_t n = sendmsg(fd, &msg, MSG_NOSIGNAL);
        if (n < 0) { if (errno == EINTR) continue; return -errno; }
        if (n == 0) return -EPIPE;

        while (iovcnt > 0 && (size_t)n >= iov->iov_len) {
            n -= (ssize_t)iov->iov_len;
            iov++;
            iovcnt--;
        }
        if (iovcnt > 0) {
            iov->iov_base = (char *)iov->iov_base + n;
            iov->iov_len -= (size_t)n;
        }
    }
    return 0;
}

static int recv_all(int fd, void *buf, size_t len)
{
    char *p = buf;
    while (len > 0) {
        ssize_t n = recv(fd, p, len, 0);
        if (n < 0) { if (errno == EINTR) continue; return -errno; }
        if (n == 0) return -ECONNRESET;
        p += n; len -= (size_t)n;
    }
    return 0;
}

static int client_send_request(int fd, uint16_t op, const char *path,
                               int argc, char **argv)
{
    if (argc < 0 || argc > FLUXIPC_MAX_ARGS || (argc > 0 && !argv))
        return -EINVAL;

    size_t plen = path ? strlen(path) : 0;
    if (plen > UINT16_MAX) return -EINVAL;

    size_t arg_total = 0;
    for (int i = 0; i < argc; i++) {
        size_t n = strlen(argv[i]) + 1;
        if (arg_total > UINT32_MAX - n) return -E2BIG;
        arg_total += n;
    }

    fluxipc_req_hdr_t req = {
        .magic    = FLUXIPC_PROTO_MAGIC,
        .op       = op,
        .path_len = (uint16_t)plen,
        .arg_len  = (uint32_t)arg_total,
    };

    struct iovec iov[FLUXIPC_MAX_ARGS + 2];
    int iovcnt = 0;
    iov[iovcnt].iov_base = &req;
    iov[iovcnt].iov_len  = sizeof(req);
    iovcnt++;
    if (plen > 0) {
        iov[iovcnt].iov_base = (void *)path;
        iov[iovcnt].iov_len  = plen;
        iovcnt++;
    }
    for (int i = 0; i < argc; i++) {
        iov[iovcnt].iov_base = argv[i];
        iov[iovcnt].iov_len  = strlen(argv[i]) + 1;
        iovcnt++;
    }

    return send_iov_all(fd, iov, iovcnt);
}

static int client_connect(const char *sock_path)
{
    if (!sock_path || !sock_path[0]) return -EINVAL;

    struct sockaddr_un addr;
    size_t slen = strlen(sock_path);
    if (slen >= sizeof(addr.sun_path)) return -ENAMETOOLONG;

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -errno;

    apply_client_timeouts(fd);

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    memcpy(addr.sun_path, sock_path, slen + 1);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        int e = errno; close(fd); return -e;
    }
    return fd;
}

/** Shared body of fluxipc_call()/fluxipc_call_json(): differs only in op. */
static int call_buf(const char *sock_path, uint16_t op, const char *ipc_path,
                    int argc, char **argv,
                    void *out_buf, size_t out_cap, size_t *out_len)
{
    int fd = client_connect(sock_path);
    if (fd < 0) return fd;

    int rc = client_send_request(fd, op, ipc_path, argc, argv);
    if (rc < 0) { close(fd); return norm_timeout(rc); }

    fluxipc_resp_hdr_t resp;
    rc = recv_all(fd, &resp, sizeof(resp));
    if (rc < 0) { close(fd); return norm_timeout(rc) == rc ? -EIO : -ETIMEDOUT; }
    if (resp.magic != FLUXIPC_PROTO_MAGIC) { close(fd); return -EPROTO; }
    if (resp.data_len > FLUXIPC_RESP_MAX)  { close(fd); return -EMSGSIZE; }

    if (resp.data_len > 0 && out_buf) {
        size_t to_read = resp.data_len < out_cap ? resp.data_len : out_cap;
        rc = recv_all(fd, out_buf, to_read);
        if (rc < 0) { close(fd); return -EIO; }
        if (out_len) *out_len = to_read;
        char drain[256];
        size_t rem = resp.data_len - to_read;
        while (rem > 0) {
            size_t n = rem < sizeof(drain) ? rem : sizeof(drain);
            if (recv_all(fd, drain, n) < 0) break;
            rem -= n;
        }
    } else if (out_len) {
        *out_len = 0;
    }

    close(fd);
    return resp.status;
}

int fluxipc_call(const char *sock_path, const char *ipc_path,
                 int argc, char **argv,
                 void *out_buf, size_t out_cap, size_t *out_len)
{
    return call_buf(sock_path, FLUXIPC_OP_CALL, ipc_path, argc, argv,
                    out_buf, out_cap, out_len);
}

int fluxipc_call_json(const char *sock_path, const char *ipc_path,
                      int argc, char **argv,
                      void *out_buf, size_t out_cap, size_t *out_len)
{
    return call_buf(sock_path, FLUXIPC_OP_CALL_JSON, ipc_path, argc, argv,
                    out_buf, out_cap, out_len);
}

int sock_call_alloc(const char *sock_path, uint16_t op, const char *ipc_path,
                    int argc, char **argv, char **out, size_t *out_len)
{
    if (out)     *out = NULL;
    if (out_len) *out_len = 0;

    int fd = client_connect(sock_path);
    if (fd < 0) return fd;

    int rc = client_send_request(fd, op, ipc_path, argc, argv);
    if (rc < 0) { close(fd); return norm_timeout(rc); }

    fluxipc_resp_hdr_t resp;
    rc = recv_all(fd, &resp, sizeof(resp));
    if (rc < 0) { close(fd); return norm_timeout(rc) == rc ? -EIO : -ETIMEDOUT; }
    if (resp.magic != FLUXIPC_PROTO_MAGIC) { close(fd); return -EPROTO; }
    if (resp.data_len > FLUXIPC_RESP_MAX)  { close(fd); return -EMSGSIZE; }

    char *buf = NULL;
    if (resp.data_len > 0) {
        buf = malloc((size_t)resp.data_len + 1);
        if (!buf) { close(fd); return -ENOMEM; }
        if (recv_all(fd, buf, resp.data_len) < 0) {
            free(buf); close(fd); return -EIO;
        }
        buf[resp.data_len] = '\0';
    }
    close(fd);

    size_t rlen = buf ? resp.data_len : 0;
    if (out) *out = buf; else free(buf);
    if (out_len) *out_len = rlen;
    return resp.status;
}
