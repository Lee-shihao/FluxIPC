/**
 * fluxipc_cli.c – universal client / interactive shell
 *
 * Invocation grammar:
 *
 *   fluxipc-cli <server> [command] [args...]
 *
 *   fluxipc-cli <server>                        list registered IPC paths
 *   fluxipc-cli <server> -l|--list              list registered IPC paths
 *   fluxipc-cli <server> -c|--call <path> [args...]   call one endpoint
 *   fluxipc-cli <server> -c --json <path> [args...]   call in JSON form
 *   fluxipc-cli <server> -i|--interactive       enter the interactive shell
 *   fluxipc-cli -h|--help                       show help
 *
 * The first positional argument is always the server (program) name; the
 * optional second argument selects the action.  With no action the endpoint
 * list is shown, which keeps a bare `<server>` script-friendly.
 *
 * Runs fine as ordinary user (no sudo needed) because:
 *   - socket has mode 0666
 *   - /run/user/<uid>/<prog>-fluxipc/ has mode 0755
 */

#include "fluxipc.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* Implemented alongside the CLI target (not part of the core library). */
int fluxipc_interactive_init(void);

static void print_help(const char *argv0)
{
    printf(
        "Usage:\n"
        "  %s <server>                                  list registered IPC paths\n"
        "  %s <server> -l, --list                       list registered IPC paths\n"
        "  %s <server> -c, --call <path> [args...]      call one endpoint\n"
        "  %s <server> -c --json <path> [args...]       call in JSON form\n"
        "  %s <server> -i, --interactive                enter the REPL (Tab completes)\n"
        "  %s -h, --help                                show this message\n"
        "\nExamples:\n"
        "  %s myapp\n"
        "  %s myapp --list\n"
        "  %s myapp --call /devices/stub/xxx/name\n"
        "  %s myapp -c /demo/arithmetic/add 7 3\n"
        "  %s myapp -c --json /system/info\n"
        "  %s myapp -i\n",
        argv0, argv0, argv0, argv0, argv0, argv0,
        argv0, argv0, argv0, argv0, argv0, argv0);
}

static void print_list_entry(const char *path, uint32_t id,
                              const char *usage, void *userdata)
{
    (void)userdata;
    printf("%-42s  %-6u  %s\n", path, id, usage[0] ? usage : "-");
}

/** @return 0 on success, 1 on failure (server unreachable). */
static int cmd_list(const char *prog_name)
{
    printf("\n%-42s  %-6s  %s\n", "PATH", "ID", "USAGE");
    printf("%-42s  %-6s  %s\n",
           "------------------------------------------",
           "------", "-----------------------------");
    int rc = fluxipc_list_endpoints(prog_name, print_list_entry, NULL);
    if (rc < 0) {
        fprintf(stderr, "fluxipc: cannot reach server '%s' "
                "(is it running?)\n", prog_name);
        return 1;
    }
    printf("\n");
    return 0;
}

/** Call one endpoint over the server's Unix socket.
 *  argv[0] is the endpoint path, followed by call arguments.
 *  @return process exit status. */
static int cmd_call(const char *prog_name, const char *path,
                    int argc, char **argv)
{
    char sock_path[FLUXIPC_PATH_MAX];
    snprintf(sock_path, sizeof(sock_path),
             "/run/user/%d/%s-fluxipc/%s.sock", getuid(), prog_name, prog_name);

    char   out[64 * 1024];
    size_t out_len = 0;
    int rc = fluxipc_call(sock_path, path, argc, argv,
                          out, sizeof(out), &out_len);
    if (rc >= 0 && out_len > 0) {
        fwrite(out, 1, out_len, stdout);
        putchar('\n');
    }

    if (rc < 0) {
        fprintf(stderr, "fluxipc error %d: %s\n", rc, strerror(-rc));
        return 1;
    }
    return 0;
}

/** Pretty-print compact JSON with 2-space indentation.  A minimal streaming
 *  re-formatter: strings are copied verbatim, containers break onto new
 *  lines, empty {} / [] stay inline.  No parsing, no third-party code. */
static void json_pretty(FILE *fp, const char *s, size_t n)
{
    int depth = 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        switch (c) {
        case '{': case '[': {
            char close = (c == '{') ? '}' : ']';
            if (i + 1 < n && s[i + 1] == close) {   /* {} / [] stay inline */
                fputc(c, fp);
                fputc(close, fp);
                i++;
                break;
            }
            fputc(c, fp);
            depth++;
            fputc('\n', fp);
            for (int k = 0; k < depth; k++) fputs("  ", fp);
            break;
        }
        case '}': case ']':
            depth--;
            fputc('\n', fp);
            for (int k = 0; k < depth; k++) fputs("  ", fp);
            fputc(c, fp);
            break;
        case ',':
            fputs(",\n", fp);
            for (int k = 0; k < depth; k++) fputs("  ", fp);
            break;
        case ':':
            fputs(": ", fp);
            break;
        case '"':                                   /* copy string verbatim */
            fputc(c, fp);
            i++;
            while (i < n && s[i] != '"') {
                fputc(s[i], fp);
                if (s[i] == '\\' && i + 1 < n) {    /* keep escapes paired */
                    i++;
                    fputc(s[i], fp);
                }
                i++;
            }
            if (i < n) fputc('"', fp);
            break;
        default:                                    /* number / literal / ws */
            if (!isspace((unsigned char)c)) fputc(c, fp);
        }
    }
    fputc('\n', fp);
}

/** JSON variant of cmd_call(): requests the endpoint's JSON twin and
 *  pretty-prints the wire envelope
 *    {"status":N,"error":"..."|null,"data":<payload|null>}
 *  Errors are JSON like everything else — no text fallback.  When the body
 *  is empty (old server, timeout, ...) the envelope is synthesized locally.
 *  @return 0 when status == 0, 1 otherwise. */
static int cmd_call_json(const char *prog_name, const char *path,
                         int argc, char **argv)
{
    char sock_path[FLUXIPC_PATH_MAX];
    snprintf(sock_path, sizeof(sock_path),
             "/run/user/%d/%s-fluxipc/%s.sock", getuid(), prog_name, prog_name);

    char   out[64 * 1024];
    size_t out_len = 0;
    int rc = fluxipc_call_json(sock_path, path, argc, argv,
                               out, sizeof(out), &out_len);
    if (out_len == 0) {
        /* no body came back: build the envelope locally from the status */
        fluxipc_json_t j;
        fluxipc_json_begin(&j, out, sizeof(out));
        fluxipc_json_obj_begin(&j);
        fluxipc_json_kv_int (&j, "status", rc);
        fluxipc_json_kv_str (&j, "error", rc == 0 ? NULL : strerror(-rc));
        fluxipc_json_kv_null(&j, "data");
        fluxipc_json_obj_end(&j);
        out_len = fluxipc_json_finish(&j);
    }

    json_pretty(stdout, out, out_len);
    return rc == 0 ? 0 : 1;
}

int main(int argc, char **argv)
{
    if (argc < 2) { print_help(argv[0]); return 1; }

    /* Global help, before the server name. */
    if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        print_help(argv[0]);
        return 0;
    }

    /* The first positional argument is always the server name. */
    if (argv[1][0] == '-') {
        fprintf(stderr, "fluxipc: expected <server> as the first argument\n\n");
        print_help(argv[0]);
        return 1;
    }

    const char *prog = argv[1];

    /* No action given → list endpoints (safe, script-friendly default). */
    if (argc == 2)
        return cmd_list(prog);

    const char *cmd = argv[2];

    if (strcmp(cmd, "-l") == 0 || strcmp(cmd, "--list") == 0) {
        if (argc > 3) {
            fprintf(stderr, "fluxipc: --list takes no further arguments\n");
            return 1;
        }
        return cmd_list(prog);
    }

    if (strcmp(cmd, "-i") == 0 || strcmp(cmd, "--interactive") == 0) {
        if (argc > 3) {
            fprintf(stderr,
                    "fluxipc: --interactive takes no further arguments\n");
            return 1;
        }
        return fluxipc_interactive_init();
    }

    if (strcmp(cmd, "-c") == 0 || strcmp(cmd, "--call") == 0) {
        int i = 3;
        int want_json = 0;
        while (i < argc &&
               (strcmp(argv[i], "-j") == 0 || strcmp(argv[i], "--json") == 0)) {
            want_json = 1;
            i++;
        }
        if (i >= argc) {
            fprintf(stderr, "fluxipc: --call requires <path>\n");
            return 1;
        }

        const char *path = argv[i];

        /* Text IPC keeps the original contract: argv[0] == endpoint path. */
        return want_json
            ? cmd_call_json(prog, path, argc - i, argv + i)
            : cmd_call(prog, path, argc - i, argv + i);
    }

    if (strcmp(cmd, "-h") == 0 || strcmp(cmd, "--help") == 0) {
        print_help(argv[0]);
        return 0;
    }

    fprintf(stderr, "fluxipc: unknown command '%s'\n\n", cmd);
    print_help(argv[0]);
    return 1;
}
