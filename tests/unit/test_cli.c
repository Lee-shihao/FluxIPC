/**
 * test_cli.c – white-box tests for the command-line client.
 *
 * Grammar: fluxipc-cli <server> [-l|--list] [-c|--call <path> [args]] [-i|--interactive]
 *
 * The CLI owns a main(); rename it and include the source so its helpers can
 * be driven directly with captured output.
 */

#include "ut_common.h"

#define main fluxipc_cli_main
#include "../../cli/fluxipc_cli.c"
#undef main

#include <string.h>

/* ── server-backed fixture (for --call / --list success) ─────────────────── */

static int cli_setup(void **state)
{
    (void)state;
    ut_server_up();
    ut_server_pump_start();
    return 0;
}

static int cli_teardown(void **state)
{
    (void)state;
    ut_server_pump_stop();
    ut_server_down();
    return 0;
}

/* ── help / list errors ──────────────────────────────────────────────────── */

static void test_print_help(void **state)
{
    (void)state;
    ut_capture_begin();
    print_help("fluxipc-cli");
    const char *out = ut_capture_end();
    assert_non_null(strstr(out, "--list"));
    assert_non_null(strstr(out, "--call"));
    assert_non_null(strstr(out, "--interactive"));
    assert_non_null(strstr(out, "<server>"));
}

static void test_cmd_list_missing_server(void **state)
{
    (void)state;
    ut_capture_begin();
    int rc = cmd_list("definitely_not_a_server_xyz");
    const char *out = ut_capture_end();
    assert_int_equal(rc, 1);
    assert_non_null(strstr(out, "cannot reach server"));
}

/* ── argument handling ───────────────────────────────────────────────────── */

static void test_main_arg_errors(void **state)
{
    (void)state;

    /* no arguments at all */
    char *noargs[] = { (char *)"fluxipc-cli", NULL };
    ut_capture_begin();
    int rc = fluxipc_cli_main(1, noargs);
    ut_capture_end();
    assert_int_equal(rc, 1);

    /* global help */
    char *help[] = { (char *)"fluxipc-cli", (char *)"--help", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(2, help);
    ut_capture_end();
    assert_int_equal(rc, 0);

    char *help_short[] = { (char *)"fluxipc-cli", (char *)"-h", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(2, help_short);
    ut_capture_end();
    assert_int_equal(rc, 0);

    /* first positional argument must be the server, not a flag */
    char *flag_first[] = { (char *)"fluxipc-cli", (char *)"--list", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(2, flag_first);
    const char *out = ut_capture_end();
    assert_int_equal(rc, 1);
    assert_non_null(strstr(out, "expected <server>"));

    /* bare <server> with no action → list; unreachable → failure */
    char *server_only[] = { (char *)"fluxipc-cli",
                            (char *)"no_such_server_zzz", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(2, server_only);
    out = ut_capture_end();
    assert_int_equal(rc, 1);
    assert_non_null(strstr(out, "cannot reach server"));

    /* --list with trailing junk is rejected */
    char *list_extra[] = { (char *)"fluxipc-cli", (char *)"srv",
                           (char *)"--list", (char *)"junk", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(4, list_extra);
    ut_capture_end();
    assert_int_equal(rc, 1);

    /* --interactive with trailing junk is rejected (avoids entering REPL) */
    char *inter_extra[] = { (char *)"fluxipc-cli", (char *)"srv",
                            (char *)"--interactive", (char *)"junk", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(4, inter_extra);
    ut_capture_end();
    assert_int_equal(rc, 1);

    /* --call without a path is rejected */
    char *call_nopath[] = { (char *)"fluxipc-cli", (char *)"srv",
                            (char *)"--call", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(3, call_nopath);
    out = ut_capture_end();
    assert_int_equal(rc, 1);
    assert_non_null(strstr(out, "requires <path>"));

    /* unknown command */
    char *unknown[] = { (char *)"fluxipc-cli", (char *)"srv",
                        (char *)"--nope", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(3, unknown);
    out = ut_capture_end();
    assert_int_equal(rc, 1);
    assert_non_null(strstr(out, "unknown command"));
}

/* ── success paths (real server + pump) ──────────────────────────────────── */

/* JSON twin used by the --json CLI tests (compact {"hi":true} output). */
static int cli_json_hi(void *d, int argc, char **argv, fluxipc_json_t *j)
{
    (void)d; (void)argc; (void)argv;
    fluxipc_json_obj_begin(j);
    fluxipc_json_kv_bool(j, "hi", 1);
    fluxipc_json_obj_end(j);
    return 0;
}

static void test_call_success(void **state)
{
    (void)state;
    fluxipc_method_t m = { .ipc = ut_ipc_echo, .data = (void *)"PONG" };
    fluxipc_node_leaf(fluxipc_tree_root(), "ping", &m);

    char *av[] = { (char *)"fluxipc-cli", (char *)ut_server_name(),
                   (char *)"-c", (char *)"/ping", NULL };
    ut_capture_begin();
    int rc = fluxipc_cli_main(4, av);
    const char *out = ut_capture_end();
    assert_int_equal(rc, 0);
    assert_non_null(strstr(out, "PONG"));

    /* long form with extra call arguments */
    char *av2[] = { (char *)"fluxipc-cli", (char *)ut_server_name(),
                    (char *)"--call", (char *)"/ping",
                    (char *)"extra", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(5, av2);
    out = ut_capture_end();
    assert_int_equal(rc, 0);
    assert_non_null(strstr(out, "PONG"));
}

static void test_call_json(void **state)
{
    (void)state;
    fluxipc_method_t m = { .ipc = ut_ipc_echo, .ipc_json = cli_json_hi,
                           .data = (void *)"PONG", .summary = "both" };
    fluxipc_node_leaf(fluxipc_tree_root(), "pingj", &m);

    /* --json pretty-prints the envelope with the twin under "data" */
    char *av[] = { (char *)"fluxipc-cli", (char *)ut_server_name(),
                   (char *)"-c", (char *)"--json", (char *)"/pingj", NULL };
    ut_capture_begin();
    int rc = fluxipc_cli_main(5, av);
    const char *out = ut_capture_end();
    assert_int_equal(rc, 0);
    assert_non_null(strstr(out, "\"status\": 0"));
    assert_non_null(strstr(out, "\"error\": null"));
    assert_non_null(strstr(out, "\"hi\": true"));

    /* short -j alias behaves identically */
    char *av2[] = { (char *)"fluxipc-cli", (char *)ut_server_name(),
                    (char *)"-c", (char *)"-j", (char *)"/pingj", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(5, av2);
    out = ut_capture_end();
    assert_int_equal(rc, 0);
    assert_non_null(strstr(out, "\"hi\": true"));
}

static void test_call_json_error(void **state)
{
    (void)state;
    fluxipc_method_t m = { .ipc = ut_ipc_echo, .data = (void *)"PONG" };
    fluxipc_node_leaf(fluxipc_tree_root(), "textonly", &m);

    /* endpoint without a JSON twin: error envelope, exit 1, no text fallback */
    char *av[] = { (char *)"fluxipc-cli", (char *)ut_server_name(),
                   (char *)"-c", (char *)"--json", (char *)"/textonly", NULL };
    ut_capture_begin();
    int rc = fluxipc_cli_main(5, av);
    const char *out = ut_capture_end();
    assert_int_equal(rc, 1);
    assert_non_null(strstr(out, "\"error\": \"Operation not supported\""));
    assert_non_null(strstr(out, "\"data\": null"));
    assert_null(strstr(out, "PONG"));

    /* unknown path: error envelope with the errno reason */
    char *av2[] = { (char *)"fluxipc-cli", (char *)ut_server_name(),
                    (char *)"-c", (char *)"-j", (char *)"/no/such/path", NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(5, av2);
    out = ut_capture_end();
    assert_int_equal(rc, 1);
    assert_non_null(strstr(out, "\"error\": \"No such file or directory\""));
}

static void test_list_success(void **state)
{
    (void)state;
    fluxipc_method_t m = { .ipc = ut_ipc_echo, .summary = "ping me" };
    fluxipc_node_leaf(fluxipc_tree_root(), "ping", &m);

    /* explicit --list */
    char *av[] = { (char *)"fluxipc-cli", (char *)ut_server_name(),
                   (char *)"--list", NULL };
    ut_capture_begin();
    int rc = fluxipc_cli_main(3, av);
    const char *out = ut_capture_end();
    assert_int_equal(rc, 0);
    assert_non_null(strstr(out, "/ping"));
    assert_non_null(strstr(out, "ping me"));

    /* bare <server> defaults to listing */
    char *av2[] = { (char *)"fluxipc-cli", (char *)ut_server_name(), NULL };
    ut_capture_begin();
    rc = fluxipc_cli_main(2, av2);
    out = ut_capture_end();
    assert_int_equal(rc, 0);
    assert_non_null(strstr(out, "/ping"));
}

int ut_cli(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_print_help),
        cmocka_unit_test(test_cmd_list_missing_server),
        cmocka_unit_test(test_main_arg_errors),
        cmocka_unit_test_setup_teardown(test_call_success,
                                        cli_setup, cli_teardown),
        cmocka_unit_test_setup_teardown(test_call_json,
                                        cli_setup, cli_teardown),
        cmocka_unit_test_setup_teardown(test_call_json_error,
                                        cli_setup, cli_teardown),
        cmocka_unit_test_setup_teardown(test_list_success,
                                        cli_setup, cli_teardown),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
