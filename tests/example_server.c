/**
 * example_server.c – FluxIPC demo server (IPC only)
 *
 * Demonstrates the recommended threading model: the library creates no
 * threads.  main() registers the endpoints and then starts a host-created
 * thread that runs fluxipc_run(); the main thread stays free for application
 * work and wakes up when /system/shutdown is called.
 *
 * Try:
 *   ./example_server
 *   fluxipc-cli example_server -c /system/info
 *   fluxipc-cli example_server -c --json /system/info
 *   fluxipc-cli example_server -c /demo/arithmetic/add 7 3
 *   fluxipc-cli example_server --list
 *
 * Endpoint taxonomy (every kind has a JSON twin unless noted):
 *   read-only info      /system/info, /system/uptime, /system/version
 *   compute             /demo/arithmetic/add, /demo/arithmetic/mul
 *   argument echo       /demo/echo
 *   stateful counter    /demo/counter
 *   scalar get/set with
 *   range validation    /config/log_level, /config/max_clients,
 *                       /module/sensor/config
 *   float readout       /module/sensor/status
 *   dynamic per-instance
 *   registration        /devices/.../{name,value,info}
 *   compile-time reg.   /system/compiled (JSON twin added via merge)
 *   text-only demo      /demo/plain (op=3 answers -EOPNOTSUPP)
 */

#include "fluxipc.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>

/* ==========================================================================
 *  Handler helpers
 * ========================================================================== */

/* IPC: formatted text into the caller buffer (the original contract). */
static int ipc_out(void *out, size_t cap, size_t *len, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf((char *)out, cap, fmt, ap);
    va_end(ap);
    if (n < 0) { if (len) *len = 0; return -EINVAL; }
    if (len) *len = (size_t)n < cap ? (size_t)n : cap ? cap - 1 : 0;
    return 0;
}

static int arg_int(int argc, char **argv, int idx, int def)
{
    if (idx >= argc || !argv[idx]) return def;
    char *end = NULL;
    long v = strtol(argv[idx], &end, 10);
    return (end && *end == '\0') ? (int)v : def;
}

/* ==========================================================================
 *  Shared application state
 * ========================================================================== */

static time_t  g_start_time;
static int     g_log_level   = 3;
static int     g_max_clients = 32;
static long    g_counter;

static sem_t   g_shutdown_sem;

/* ==========================================================================
 *  system
 * ========================================================================== */

static int system_info_ipc(void *d, int argc, char **argv,
                           void *out, size_t cap, size_t *len)
{
    (void)d; (void)argc; (void)argv;
    return ipc_out(out, cap, len, "program=example_server pid=%d uid=%d",
                   getpid(), getuid());
}

/* JSON twin of /system/info, built with the built-in writer — the handler
 * only describes the data; one endpoint, two formats (FLUXIPC_METHOD2). */
static int system_info_json(void *d, int argc, char **argv, fluxipc_json_t *j)
{
    (void)d; (void)argc; (void)argv;
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_str (j, "service", "example_server");
    fluxipc_json_kv_int (j, "pid", (long long)getpid());
    fluxipc_json_kv_int (j, "uid", (long long)getuid());
    fluxipc_json_obj_end(j);
    return 0;
}

static int system_uptime_ipc(void *d, int argc, char **argv,
                             void *out, size_t cap, size_t *len)
{
    (void)d; (void)argc; (void)argv;
    long up = (long)(time(NULL) - g_start_time);
    return ipc_out(out, cap, len, "uptime_seconds=%ld uptime_minutes=%ld",
                   up, up / 60);
}

static int system_uptime_json(void *d, int argc, char **argv, fluxipc_json_t *j)
{
    (void)d; (void)argc; (void)argv;
    long up = (long)(time(NULL) - g_start_time);
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_int(j, "uptime_seconds", up);
    fluxipc_json_kv_int(j, "uptime_minutes", up / 60);
    fluxipc_json_obj_end(j);
    return 0;
}

static int system_version_ipc(void *d, int argc, char **argv,
                              void *out, size_t cap, size_t *len)
{
    (void)d; (void)argc; (void)argv;
    return ipc_out(out, cap, len, "version=2.2.0 build_date=%s", __DATE__);
}

static int system_version_json(void *d, int argc, char **argv,
                               fluxipc_json_t *j)
{
    (void)d; (void)argc; (void)argv;
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_str(j, "version", "2.2.0");
    fluxipc_json_kv_str(j, "build_date", __DATE__);
    fluxipc_json_obj_end(j);
    return 0;
}

static int system_shutdown_ipc(void *d, int argc, char **argv,
                               void *out, size_t cap, size_t *len)
{
    (void)d; (void)argc; (void)argv;
    fluxipc_stop();
    sem_post(&g_shutdown_sem);
    return ipc_out(out, cap, len, "shutting down... bye!");
}

static int system_shutdown_json(void *d, int argc, char **argv,
                                fluxipc_json_t *j)
{
    (void)d; (void)argc; (void)argv;
    fluxipc_stop();
    sem_post(&g_shutdown_sem);
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_str (j, "action", "shutdown");
    fluxipc_json_kv_bool(j, "graceful", 1);
    fluxipc_json_obj_end(j);
    return 0;
}

/* ==========================================================================
 *  demo
 * ========================================================================== */

static int demo_echo_ipc(void *d, int argc, char **argv,
                         void *out, size_t cap, size_t *len)
{
    (void)d;
    size_t used = 0;
    for (int i = 1; i < argc; i++) {
        int n = snprintf((char *)out + used, used < cap ? cap - used : 0,
                         "%s%s", i > 1 ? " " : "", argv[i]);
        if (n > 0) used += (size_t)n;
        if (used >= cap) break;
    }
    if (used > cap) used = cap;
    if (len) *len = used;
    return 0;
}

/* JSON echo: arguments as a string array — shows array emission. */
static int demo_echo_json(void *d, int argc, char **argv, fluxipc_json_t *j)
{
    (void)d;
    fluxipc_json_obj_begin(j);
    fluxipc_json_key(j, "echo");
    fluxipc_json_arr_begin(j);
    for (int i = 1; i < argc; i++)
        fluxipc_json_str(j, argv[i]);
    fluxipc_json_arr_end(j);
    fluxipc_json_kv_int(j, "count", argc - 1);
    fluxipc_json_obj_end(j);
    return 0;
}

static int demo_counter_ipc(void *d, int argc, char **argv,
                            void *out, size_t cap, size_t *len)
{
    (void)d; (void)argc; (void)argv;
    /* The dispatch thread is single-threaded; no extra locking needed. */
    return ipc_out(out, cap, len, "counter=%ld", ++g_counter);
}

static int demo_counter_json(void *d, int argc, char **argv, fluxipc_json_t *j)
{
    (void)d; (void)argc; (void)argv;
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_int(j, "counter", ++g_counter);
    fluxipc_json_kv_int(j, "pid", (long long)getpid());
    fluxipc_json_obj_end(j);
    return 0;
}

static int demo_add_ipc(void *d, int argc, char **argv,
                        void *out, size_t cap, size_t *len)
{
    (void)d;
    int a = arg_int(argc, argv, 1, 0);
    int b = arg_int(argc, argv, 2, 0);
    return ipc_out(out, cap, len, "%d", a + b);
}

static int demo_add_json(void *d, int argc, char **argv, fluxipc_json_t *j)
{
    (void)d;
    int a = arg_int(argc, argv, 1, 0);
    int b = arg_int(argc, argv, 2, 0);
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_int(j, "a", a);
    fluxipc_json_kv_int(j, "b", b);
    fluxipc_json_kv_int(j, "sum", a + b);
    fluxipc_json_obj_end(j);
    return 0;
}

static int demo_mul_ipc(void *d, int argc, char **argv,
                        void *out, size_t cap, size_t *len)
{
    (void)d;
    int a = arg_int(argc, argv, 1, 0);
    int b = arg_int(argc, argv, 2, 0);
    return ipc_out(out, cap, len, "%d", a * b);
}

static int demo_mul_json(void *d, int argc, char **argv, fluxipc_json_t *j)
{
    (void)d;
    int a = arg_int(argc, argv, 1, 0);
    int b = arg_int(argc, argv, 2, 0);
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_int(j, "a", a);
    fluxipc_json_kv_int(j, "b", b);
    fluxipc_json_kv_int(j, "product", a * b);
    fluxipc_json_obj_end(j);
    return 0;
}

/* Text-only on purpose: shows what op=3 sees on a twin-less endpoint
 * (-EOPNOTSUPP).  Every other demo kind above has a JSON twin. */
static int demo_plain_ipc(void *d, int argc, char **argv,
                          void *out, size_t cap, size_t *len)
{
    (void)d; (void)argc; (void)argv;
    return ipc_out(out, cap, len, "plain text reply (no JSON form)");
}

/* ==========================================================================
 *  module/sensor
 * ========================================================================== */

static struct {
    double temperature;
    double humidity;
    int    sample_rate_hz;
} g_sensor = { 21.5, 48.0, 10 };

static int sensor_status_ipc(void *d, int argc, char **argv,
                             void *out, size_t cap, size_t *len)
{
    (void)d; (void)argc; (void)argv;
    return ipc_out(out, cap, len,
                   "temperature=%.2f humidity=%.2f sample_rate=%d",
                   g_sensor.temperature, g_sensor.humidity,
                   g_sensor.sample_rate_hz);
}

/* Float readout: kv_num for doubles, kv_int for the rate. */
static int sensor_status_json(void *d, int argc, char **argv,
                              fluxipc_json_t *j)
{
    (void)d; (void)argc; (void)argv;
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_num(j, "temperature", g_sensor.temperature);
    fluxipc_json_kv_num(j, "humidity", g_sensor.humidity);
    fluxipc_json_kv_int(j, "sample_rate", g_sensor.sample_rate_hz);
    fluxipc_json_obj_end(j);
    return 0;
}

static int sensor_config_ipc(void *d, int argc, char **argv,
                             void *out, size_t cap, size_t *len)
{
    (void)d;
    if (argc > 1) {
        int rate = arg_int(argc, argv, 1, -1);
        if (rate <= 0 || rate > 1000)
            return ipc_out(out, cap, len, "error=rate_hz must be 1..1000");
        g_sensor.sample_rate_hz = rate;
    }
    return ipc_out(out, cap, len, "sample_rate=%d", g_sensor.sample_rate_hz);
}

/* Get/set with validation: invalid input becomes -EINVAL, so the op=3
 * envelope reports {"status":-22,"error":"Invalid argument","data":null}
 * while the text form keeps the human-readable "error=..." string. */
static int sensor_config_json(void *d, int argc, char **argv,
                              fluxipc_json_t *j)
{
    (void)d;
    if (argc > 1) {
        int rate = arg_int(argc, argv, 1, -1);
        if (rate <= 0 || rate > 1000) return -EINVAL;
        g_sensor.sample_rate_hz = rate;
    }
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_int(j, "sample_rate", g_sensor.sample_rate_hz);
    fluxipc_json_kv_int(j, "max_rate", 1000);
    fluxipc_json_obj_end(j);
    return 0;
}

/* ==========================================================================
 *  config
 * ========================================================================== */

static int config_log_level_ipc(void *d, int argc, char **argv,
                                void *out, size_t cap, size_t *len)
{
    (void)d;
    if (argc > 1) {
        int lvl = arg_int(argc, argv, 1, -1);
        if (lvl < 0 || lvl > 5)
            return ipc_out(out, cap, len, "error=level must be 0..5");
        g_log_level = lvl;
    }
    return ipc_out(out, cap, len, "log_level=%d", g_log_level);
}

static int config_log_level_json(void *d, int argc, char **argv,
                                 fluxipc_json_t *j)
{
    (void)d;
    if (argc > 1) {
        int lvl = arg_int(argc, argv, 1, -1);
        if (lvl < 0 || lvl > 5) return -EINVAL;
        g_log_level = lvl;
    }
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_int(j, "log_level", g_log_level);
    fluxipc_json_kv_int(j, "max", 5);
    fluxipc_json_obj_end(j);
    return 0;
}

static int config_max_clients_ipc(void *d, int argc, char **argv,
                                  void *out, size_t cap, size_t *len)
{
    (void)d;
    if (argc > 1) {
        int n = arg_int(argc, argv, 1, -1);
        if (n <= 0 || n > 1024)
            return ipc_out(out, cap, len, "error=max_clients must be 1..1024");
        g_max_clients = n;
    }
    return ipc_out(out, cap, len, "max_clients=%d", g_max_clients);
}

static int config_max_clients_json(void *d, int argc, char **argv,
                                   fluxipc_json_t *j)
{
    (void)d;
    if (argc > 1) {
        int n = arg_int(argc, argv, 1, -1);
        if (n <= 0 || n > 1024) return -EINVAL;
        g_max_clients = n;
    }
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_int(j, "max_clients", g_max_clients);
    fluxipc_json_kv_int(j, "max", 1024);
    fluxipc_json_obj_end(j);
    return 0;
}

/* ==========================================================================
 *  Dynamic device registration
 * ========================================================================== */

typedef struct {
    char name[64];
    int  value;
    int  min_val;
    int  max_val;
} device_ctx_t;

static int device_name_ipc(void *data, int argc, char **argv,
                           void *out, size_t cap, size_t *len)
{
    device_ctx_t *ctx = data;
    if (argc > 1 && argv[1] && argv[1][0])
        snprintf(ctx->name, sizeof(ctx->name), "%s", argv[1]);
    return ipc_out(out, cap, len, "%s", ctx->name);
}

static int device_name_json(void *data, int argc, char **argv,
                            fluxipc_json_t *j)
{
    device_ctx_t *ctx = data;
    if (argc > 1 && argv[1] && argv[1][0])
        snprintf(ctx->name, sizeof(ctx->name), "%s", argv[1]);
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_str(j, "name", ctx->name);
    fluxipc_json_obj_end(j);
    return 0;
}

static int device_value_ipc(void *data, int argc, char **argv,
                            void *out, size_t cap, size_t *len)
{
    device_ctx_t *ctx = data;
    if (argc > 1) {
        int v = arg_int(argc, argv, 1, ctx->value);
        if (v < ctx->min_val || v > ctx->max_val)
            return ipc_out(out, cap, len, "error=value out of range [%d,%d]",
                           ctx->min_val, ctx->max_val);
        ctx->value = v;
    }
    return ipc_out(out, cap, len, "value=%d", ctx->value);
}

static int device_value_json(void *data, int argc, char **argv,
                             fluxipc_json_t *j)
{
    device_ctx_t *ctx = data;
    if (argc > 1) {
        int v = arg_int(argc, argv, 1, ctx->value);
        if (v < ctx->min_val || v > ctx->max_val) return -ERANGE;
        ctx->value = v;
    }
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_int(j, "value", ctx->value);
    fluxipc_json_kv_int(j, "max", ctx->max_val);
    fluxipc_json_obj_end(j);
    return 0;
}

static int device_info_ipc(void *data, int argc, char **argv,
                           void *out, size_t cap, size_t *len)
{
    (void)argc; (void)argv;
    device_ctx_t *ctx = data;
    return ipc_out(out, cap, len, "name=%s value=%d range=[%d,%d]",
                   ctx->name, ctx->value, ctx->min_val, ctx->max_val);
}

/* Composite readout with a nested range array. */
static int device_info_json(void *data, int argc, char **argv,
                            fluxipc_json_t *j)
{
    (void)argc; (void)argv;
    device_ctx_t *ctx = data;
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_str (j, "name", ctx->name);
    fluxipc_json_kv_int (j, "value", ctx->value);
    fluxipc_json_key    (j, "range");
    fluxipc_json_arr_begin(j);
    fluxipc_json_int(j, ctx->min_val);
    fluxipc_json_int(j, ctx->max_val);
    fluxipc_json_arr_end(j);
    fluxipc_json_obj_end(j);
    return 0;
}

static void register_device(const char *base, const char *name,
                            int value, int min_val, int max_val)
{
    static device_ctx_t devs[8];
    static int dev_idx = 0;
    if (dev_idx >= 8) return;

    device_ctx_t *ctx = &devs[dev_idx++];
    snprintf(ctx->name, sizeof(ctx->name), "%s", name);
    ctx->value   = value;
    ctx->min_val = min_val;
    ctx->max_val = max_val;

    char path[FLUXIPC_PATH_MAX];

    snprintf(path, sizeof(path), "%s/name", base);
    fluxipc_register_method(path, &FLUXIPC_METHOD2_D(
        device_name_ipc, device_name_json, ctx, "Get or set the device name"));

    snprintf(path, sizeof(path), "%s/value", base);
    fluxipc_register_method(path, &FLUXIPC_METHOD2_D(
        device_value_ipc, device_value_json, ctx,
        "Get or set the device value (range checked)"));

    snprintf(path, sizeof(path), "%s/info", base);
    fluxipc_register_method(path, &FLUXIPC_METHOD2_D(
        device_info_ipc, device_info_json, ctx, "Show full device info"));
}

/* ==========================================================================
 *  Request observation hooks
 * ========================================================================== */

static void req_pre_hook(const fluxipc_request_t *ev, void *user)
{
    (void)user;
    printf("[hook:pre ] %s matched=%d\n", ev->path, ev->matched);
}

static void req_post_hook(const fluxipc_request_t *ev, void *user)
{
    (void)user;
    printf("[hook:post] %s status=%d\n", ev->path, ev->status);
}

/* ==========================================================================
 *  Registration
 * ========================================================================== */

/* Defined in the FLUXIPC_STATIC section below; register_endpoints() attaches
 * their JSON twin to /system/compiled via the merge rule. */
static int compiled_info_ipc(void *data, int argc, char **argv,
                             void *out, size_t cap, size_t *len);
static int compiled_info_json(void *data, int argc, char **argv,
                              fluxipc_json_t *j);

static void register_endpoints(void)
{
    /* One row per endpoint: intermediate containers are created for us.
     * Every kind carries a JSON twin (FLUXIPC_METHOD2) except /demo/plain,
     * which stays text-only on purpose to demo op=3 → -EOPNOTSUPP. */
    static const fluxipc_endpoint_t endpoints[] = {
        { "/system/info",     FLUXIPC_METHOD2(system_info_ipc, system_info_json,
                                              "Show server process info (text/JSON)") },
        { "/system/uptime",   FLUXIPC_METHOD2(system_uptime_ipc, system_uptime_json,
                                              "Show server uptime (text/JSON)") },
        { "/system/version",  FLUXIPC_METHOD2(system_version_ipc, system_version_json,
                                              "Show server version and build date (text/JSON)") },
        { "/system/shutdown", FLUXIPC_METHOD2(system_shutdown_ipc, system_shutdown_json,
                                              "Gracefully stop the server (text/JSON)") },

        { "/module/sensor/status", FLUXIPC_METHOD2(sensor_status_ipc, sensor_status_json,
                                                   "Query current sensor readings (text/JSON)") },
        { "/module/sensor/config", FLUXIPC_METHOD2(sensor_config_ipc, sensor_config_json,
                                                   "Get or set the sensor sample rate (text/JSON)") },

        { "/config/log_level",   FLUXIPC_METHOD2(config_log_level_ipc, config_log_level_json,
                                                 "Get or set server log level (0-5, text/JSON)") },
        { "/config/max_clients", FLUXIPC_METHOD2(config_max_clients_ipc, config_max_clients_json,
                                                 "Get or set max concurrent clients (text/JSON)") },

        { "/demo/echo",           FLUXIPC_METHOD2(demo_echo_ipc, demo_echo_json,
                                                  "Echo back all arguments (text/JSON)") },
        { "/demo/counter",        FLUXIPC_METHOD2(demo_counter_ipc, demo_counter_json,
                                                  "Atomically increment and return counter (text/JSON)") },
        { "/demo/arithmetic/add", FLUXIPC_METHOD2(demo_add_ipc, demo_add_json,
                                                  "Add two integers (text/JSON)") },
        { "/demo/arithmetic/mul", FLUXIPC_METHOD2(demo_mul_ipc, demo_mul_json,
                                                  "Multiply two integers (text/JSON)") },
        { "/demo/plain",          FLUXIPC_METHOD(demo_plain_ipc,
                                                 "Text-only demo: op=3 answers -EOPNOTSUPP") },
    };
    fluxipc_register_all(endpoints, sizeof(endpoints) / sizeof(endpoints[0]));

    register_device("/devices/stub/primary",   "stub-primary",   100,   0, 255);
    register_device("/devices/stub/secondary", "stub-secondary",  50, -50, 150);
    register_device("/devices/io/led",         "status-led",      1,   0, 1);
    register_device("/devices/io/relay",       "power-relay",     0,   0, 1);

    /* attach the JSON twin to the FLUXIPC_STATIC endpoint (merge fills it) */
    fluxipc_register_method("/system/compiled", &FLUXIPC_METHOD2(
        compiled_info_ipc, compiled_info_json,
        "Compile-time registered endpoint (text/JSON)"));
}

/* ==========================================================================
 *  Compile-time endpoint (FLUXIPC_STATIC)
 *
 *  Queued by a constructor before main(); registered by
 *  fluxipc_server_init().  No linker section or -rdynamic required.
 * ========================================================================== */

static int compiled_info_ipc(void *data, int argc, char **argv,
                             void *out, size_t cap, size_t *len)
{
    (void)argc; (void)argv;
    return ipc_out(out, cap, len, "compiled endpoint: %s",
                   (const char *)data);
}
FLUXIPC_STATIC("/system/compiled", "Compile-time registered endpoint", 0,
               compiled_info_ipc, "FLUXIPC_STATIC");

/* The FLUXIPC_STATIC macro is text-only; the JSON twin is attached after
 * server_init() via the register-merge rule (only empty fields are filled). */
static int compiled_info_json(void *data, int argc, char **argv,
                              fluxipc_json_t *j)
{
    (void)argc; (void)argv;
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_str(j, "compiled", (const char *)data);
    fluxipc_json_obj_end(j);
    return 0;
}

/* ==========================================================================
 *  main – host-owned thread scheduling
 * ========================================================================== */

static void sig_handler(int s)
{
    (void)s;
    fluxipc_stop();
    sem_post(&g_shutdown_sem);
}

static void *server_thread(void *arg)
{
    (void)arg;
    int rc = fluxipc_run();
    if (rc < 0)
        fprintf(stderr, "fluxipc_run: %d (%s)\n", rc, strerror(-rc));
    sem_post(&g_shutdown_sem);
    return NULL;
}

int main(void)
{
    g_start_time = time(NULL);
    sem_init(&g_shutdown_sem, 0, 0);
    signal(SIGINT,  sig_handler);
    signal(SIGTERM, sig_handler);

    int rc = fluxipc_server_init("example_server");
    if (rc < 0) {
        fprintf(stderr, "fluxipc_server_init: %d\n", rc);
        return 1;
    }

    fluxipc_set_request_hooks(req_pre_hook, req_post_hook, NULL);
    register_endpoints();
    fluxipc_usage("example_server");

    printf("Examples:\n"
           "  IPC   fluxipc-cli example_server -c /system/info\n"
           "  IPC   fluxipc-cli example_server -c --json /system/info\n"
           "  IPC   fluxipc-cli example_server -c --json /demo/arithmetic/add 7 3\n"
           "  IPC   fluxipc-cli example_server -c --json /demo/plain\n"
           "  IPC   fluxipc-cli example_server --list\n\n");

    /* The host application owns the polling thread. */
    pthread_t th;
    if (pthread_create(&th, NULL, server_thread, NULL) != 0) {
        fprintf(stderr, "example_server: cannot start polling thread\n");
        fluxipc_destroy();
        sem_destroy(&g_shutdown_sem);
        return 1;
    }

    /* Main thread is free to do application work; it sleeps until shutdown. */
    sem_wait(&g_shutdown_sem);

    printf("[server] shutting down (uptime %ld s)\n",
           (long)(time(NULL) - g_start_time));

    fluxipc_stop();            /* idempotent; also unblocks a failed loop */
    pthread_join(th, NULL);    /* destroy only after the poll thread is gone */
    fluxipc_destroy();
    sem_destroy(&g_shutdown_sem);
    return 0;
}
