/**
 * test_json.c – the built-in, dependency-free JSON writer (fluxipc_json_*).
 *
 * The writer streams into a caller buffer; every test asserts the exact
 * compact output, which is deterministic by design.
 */

#include "ut_common.h"

#include <math.h>
#include <string.h>

/* ── containers ──────────────────────────────────────────────────────────── */

static void test_empty_containers(void **state)
{
    (void)state;
    char buf[64];
    fluxipc_json_t j;

    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_obj_begin(&j);
    fluxipc_json_obj_end(&j);
    assert_int_equal(fluxipc_json_finish(&j), 2);
    assert_string_equal(buf, "{}");

    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_arr_begin(&j);
    fluxipc_json_arr_end(&j);
    assert_int_equal(fluxipc_json_finish(&j), 2);
    assert_string_equal(buf, "[]");
}

static void test_nested_containers(void **state)
{
    (void)state;
    char buf[128];
    fluxipc_json_t j;

    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_obj_begin(&j);
    fluxipc_json_key(&j, "inner");
    fluxipc_json_obj_begin(&j);
    fluxipc_json_kv_int(&j, "x", 1);
    fluxipc_json_obj_end(&j);
    fluxipc_json_kv_int(&j, "after", 2);
    fluxipc_json_key(&j, "list");
    fluxipc_json_arr_begin(&j);
    fluxipc_json_str (&j, "a");
    fluxipc_json_int (&j, 2);
    fluxipc_json_bool(&j, 0);
    fluxipc_json_null(&j);
    fluxipc_json_arr_end(&j);
    fluxipc_json_obj_end(&j);

    size_t n = fluxipc_json_finish(&j);   /* evaluate before strlen(buf) */
    assert_int_equal(n, strlen(buf));
    assert_string_equal(buf,
        "{\"inner\":{\"x\":1},\"after\":2,\"list\":[\"a\",2,false,null]}");
}

/* ── value types ─────────────────────────────────────────────────────────── */

static void test_value_types(void **state)
{
    (void)state;
    char buf[160];
    fluxipc_json_t j;

    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_obj_begin(&j);
    fluxipc_json_kv_str (&j, "s", "hi");
    fluxipc_json_kv_int (&j, "i", -42);
    fluxipc_json_kv_int (&j, "big", 9223372036854775807LL);
    fluxipc_json_kv_num (&j, "n", 21.5);
    fluxipc_json_kv_bool(&j, "b", 1);
    fluxipc_json_kv_bool(&j, "b2", 0);
    fluxipc_json_kv_null(&j, "z");
    fluxipc_json_obj_end(&j);

    size_t n = fluxipc_json_finish(&j);   /* evaluate before strlen(buf) */
    assert_int_equal(n, strlen(buf));
    assert_string_equal(buf,
        "{\"s\":\"hi\",\"i\":-42,\"big\":9223372036854775807,"
        "\"n\":21.5,\"b\":true,\"b2\":false,\"z\":null}");
}

static void test_nonfinite_num_is_null(void **state)
{
    (void)state;
    char buf[64];
    fluxipc_json_t j;

    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_num(&j, NAN);
    assert_int_equal(fluxipc_json_finish(&j), 4);
    assert_string_equal(buf, "null");

    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_num(&j, INFINITY);
    assert_string_equal(buf, "null");
}

static void test_null_string_maps_to_null(void **state)
{
    (void)state;
    char buf[64];
    fluxipc_json_t j;

    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_str(&j, NULL);
    assert_int_equal(fluxipc_json_finish(&j), 4);
    assert_string_equal(buf, "null");
}

/* ── string escaping ─────────────────────────────────────────────────────── */

static void test_string_escaping(void **state)
{
    (void)state;
    char buf[128];
    fluxipc_json_t j;

    /* quotes, backslash, named control escapes, \u00XX, DEL passthrough */
    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_str(&j, "a\"b\\c\nd\te\bf\rf\x01g\x7f");
    fluxipc_json_finish(&j);
    assert_string_equal(buf,
        "\"a\\\"b\\\\c\\nd\\te\\bf\\rf\\u0001g\x7f\"");

    /* bytes >= 0x80 (UTF-8) pass through unchanged */
    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_str(&j, "\xe4\xb8\xad");
    fluxipc_json_finish(&j);
    assert_string_equal(buf, "\"\xe4\xb8\xad\"");

    /* empty string */
    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_str(&j, "");
    fluxipc_json_finish(&j);
    assert_string_equal(buf, "\"\"");
}

/* ── failure modes ───────────────────────────────────────────────────────── */

static void test_overflow_latches_failure(void **state)
{
    (void)state;
    char buf[8];
    fluxipc_json_t j;

    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_obj_begin(&j);
    fluxipc_json_kv_str(&j, "key", "value");        /* needs 16 bytes, cap 8 */
    assert_int_equal(fluxipc_json_finish(&j), 0);

    /* after a latch, further appends are ignored and finish stays 0 */
    fluxipc_json_int(&j, 1);
    assert_int_equal(fluxipc_json_finish(&j), 0);
}

static void test_unterminated_and_misuse(void **state)
{
    (void)state;
    char buf[64];
    fluxipc_json_t j;

    /* container left open */
    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_obj_begin(&j);
    fluxipc_json_kv_str(&j, "a", "b");
    assert_int_equal(fluxipc_json_finish(&j), 0);

    /* unbalanced obj_end */
    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_obj_end(&j);
    assert_int_equal(fluxipc_json_finish(&j), 0);

    /* key outside an object */
    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_key(&j, "k");
    assert_int_equal(fluxipc_json_finish(&j), 0);

    /* NULL / zero-size buffer */
    fluxipc_json_begin(&j, NULL, 64);
    assert_int_equal(fluxipc_json_finish(&j), 0);
    fluxipc_json_begin(&j, buf, 0);
    assert_int_equal(fluxipc_json_finish(&j), 0);
}

static void test_depth_overflow(void **state)
{
    (void)state;
    char buf[512];
    fluxipc_json_t j;

    fluxipc_json_begin(&j, buf, sizeof(buf));
    for (int i = 0; i <= FLUXIPC_JSON_MAX_DEPTH; i++)
        fluxipc_json_obj_begin(&j);
    assert_int_equal(fluxipc_json_finish(&j), 0);
}

/* ── raw embedding (envelope "data" field) ───────────────────────────────── */

static void test_raw_embeds_preserialized_json(void **state)
{
    (void)state;
    char buf[128];
    fluxipc_json_t j;

    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_obj_begin(&j);
    fluxipc_json_kv_int(&j, "status", 0);
    fluxipc_json_key   (&j, "data");
    fluxipc_json_raw   (&j, "{\"a\":1,\"b\":[2,3]}");
    fluxipc_json_obj_end(&j);
    size_t n = fluxipc_json_finish(&j);   /* evaluate before strlen(buf) */
    assert_int_equal(n, strlen(buf));
    assert_string_equal(buf, "{\"status\":0,\"data\":{\"a\":1,\"b\":[2,3]}}");

    /* raw works as an array item too */
    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_arr_begin(&j);
    fluxipc_json_raw(&j, "1");
    fluxipc_json_raw(&j, "\"s\"");
    fluxipc_json_arr_end(&j);
    fluxipc_json_finish(&j);
    assert_string_equal(buf, "[1,\"s\"]");

    /* NULL fragment is ignored; overflow through raw latches failure */
    fluxipc_json_begin(&j, buf, sizeof(buf));
    fluxipc_json_raw(&j, NULL);
    assert_int_equal(fluxipc_json_finish(&j), 0);

    fluxipc_json_begin(&j, buf, 16);
    fluxipc_json_raw(&j, "{\"aaaaaaaaaaaaaaaaaaaa\":1}");
    assert_int_equal(fluxipc_json_finish(&j), 0);
}

int ut_json(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_empty_containers),
        cmocka_unit_test(test_nested_containers),
        cmocka_unit_test(test_value_types),
        cmocka_unit_test(test_nonfinite_num_is_null),
        cmocka_unit_test(test_null_string_maps_to_null),
        cmocka_unit_test(test_string_escaping),
        cmocka_unit_test(test_overflow_latches_failure),
        cmocka_unit_test(test_unterminated_and_misuse),
        cmocka_unit_test(test_depth_overflow),
        cmocka_unit_test(test_raw_embeds_preserialized_json),
    };
    return cmocka_run_group_tests(tests, NULL, NULL);
}
