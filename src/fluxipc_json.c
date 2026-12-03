/**
 * fluxipc_json.c – built-in, dependency-free JSON writer for handlers.
 *
 * Streaming writer bound to the handler's (out, cap) buffer.  Every append
 * is bounds-checked; overflow latches @c failed and fluxipc_json_finish()
 * then reports 0 so the handler can return -ENOSPC.  No third-party code:
 * only string escaping and number formatting.
 *
 * Separators are tracked per nesting level in the public fluxipc_json_t
 * state, so both "key": value members and array items are emitted with the
 * correct commas without the caller having to think about them.
 */

#include "fluxipc.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* ─── low-level append helpers ─────────────────────────────────────────────── */

static void j_put_raw(fluxipc_json_t *j, const char *s, size_t n)
{
    if (j->failed || !s) return;
    if ((size_t)(j->end - j->p) < n) { j->failed = 1; return; }
    memcpy(j->p, s, n);
    j->p += n;
}

static void j_put_byte(fluxipc_json_t *j, char c)
{
    j_put_raw(j, &c, 1);
}

/** Emit the pending separator (if any) at the current nesting level. */
static void j_sep(fluxipc_json_t *j)
{
    if (j->depth > 0 && j->comma[j->depth]) {
        j_put_byte(j, ',');
        j->comma[j->depth] = 0;
    }
}

/** Mark the current level as holding a completed member/element. */
static void j_done(fluxipc_json_t *j)
{
    if (j->depth > 0) j->comma[j->depth] = 1;
}

/** Append a quoted, RFC 8259-escaped string (no separator bookkeeping). */
static void j_write_string(fluxipc_json_t *j, const char *val)
{
    static const char hex[] = "0123456789abcdef";

    j_put_byte(j, '"');
    const unsigned char *c = (const unsigned char *)val;
    for (; *c && !j->failed; c++) {
        switch (*c) {
        case '"':  j_put_raw(j, "\\\"", 2); break;
        case '\\': j_put_raw(j, "\\\\", 2); break;
        case '\b': j_put_raw(j, "\\b", 2);  break;
        case '\f': j_put_raw(j, "\\f", 2);  break;
        case '\n': j_put_raw(j, "\\n", 2);  break;
        case '\r': j_put_raw(j, "\\r", 2);  break;
        case '\t': j_put_raw(j, "\\t", 2);  break;
        default:
            if (*c < 0x20) {
                char esc[6] = { '\\', 'u', '0', '0',
                                hex[(*c >> 4) & 0xF], hex[*c & 0xF] };
                j_put_raw(j, esc, 6);
            } else {
                j_put_byte(j, (char)*c);   /* >= 0x80: UTF-8 passthrough */
            }
        }
    }
    j_put_byte(j, '"');
}

/* ─── public API ───────────────────────────────────────────────────────────── */

void fluxipc_json_begin(fluxipc_json_t *j, void *buf, size_t cap)
{
    if (!j) return;
    j->base     = (char *)buf;
    j->p        = (char *)buf;
    j->end      = j->p + cap;
    j->depth    = 0;
    j->comma[0] = 0;
    j->failed   = (!buf || cap == 0);
}

void fluxipc_json_obj_begin(fluxipc_json_t *j)
{
    if (!j || j->failed) return;
    if (j->depth >= FLUXIPC_JSON_MAX_DEPTH) { j->failed = 1; return; }
    j_sep(j);
    j_put_byte(j, '{');
    j->depth++;
    j->comma[j->depth] = 0;
}

void fluxipc_json_obj_end(fluxipc_json_t *j)
{
    if (!j || j->failed) return;
    if (j->depth < 1) { j->failed = 1; return; }
    j->depth--;
    j_put_byte(j, '}');
    j_done(j);
}

void fluxipc_json_arr_begin(fluxipc_json_t *j)
{
    if (!j || j->failed) return;
    if (j->depth >= FLUXIPC_JSON_MAX_DEPTH) { j->failed = 1; return; }
    j_sep(j);
    j_put_byte(j, '[');
    j->depth++;
    j->comma[j->depth] = 0;
}

void fluxipc_json_arr_end(fluxipc_json_t *j)
{
    if (!j || j->failed) return;
    if (j->depth < 1) { j->failed = 1; return; }
    j->depth--;
    j_put_byte(j, ']');
    j_done(j);
}

void fluxipc_json_key(fluxipc_json_t *j, const char *key)
{
    if (!j || j->failed) return;
    if (j->depth < 1) { j->failed = 1; return; }   /* key outside an object */
    j_sep(j);
    j_write_string(j, key ? key : "");
    j_put_byte(j, ':');
    j->comma[j->depth] = 0;   /* the following value must not add a comma */
}

void fluxipc_json_str(fluxipc_json_t *j, const char *val)
{
    if (!j || j->failed) return;
    j_sep(j);
    if (val) {
        j_write_string(j, val);
    } else {
        j_put_raw(j, "null", 4);   /* NULL string maps to JSON null */
    }
    j_done(j);
}

void fluxipc_json_int(fluxipc_json_t *j, long long val)
{
    if (!j || j->failed) return;
    char tmp[24];
    int n = snprintf(tmp, sizeof(tmp), "%lld", val);
    if (n < 0) { j->failed = 1; return; }
    j_sep(j);
    j_put_raw(j, tmp, (size_t)n);
    j_done(j);
}

void fluxipc_json_num(fluxipc_json_t *j, double val)
{
    if (!j || j->failed) return;
    if (!isfinite(val)) {
        /* NaN / ±Inf have no JSON representation → emit null */
        j_sep(j);
        j_put_raw(j, "null", 4);
        j_done(j);
        return;
    }
    char tmp[40];
    int n = snprintf(tmp, sizeof(tmp), "%.17g", val);
    if (n < 0) { j->failed = 1; return; }
    j_sep(j);
    j_put_raw(j, tmp, (size_t)n);
    j_done(j);
}

void fluxipc_json_bool(fluxipc_json_t *j, int val)
{
    if (!j || j->failed) return;
    j_sep(j);
    if (val) j_put_raw(j, "true", 4);
    else     j_put_raw(j, "false", 5);
    j_done(j);
}

void fluxipc_json_null(fluxipc_json_t *j)
{
    if (!j || j->failed) return;
    j_sep(j);
    j_put_raw(j, "null", 4);
    j_done(j);
}

void fluxipc_json_kv_str(fluxipc_json_t *j, const char *key, const char *val)
{
    fluxipc_json_key(j, key);
    fluxipc_json_str(j, val);
}

void fluxipc_json_kv_int(fluxipc_json_t *j, const char *key, long long val)
{
    fluxipc_json_key(j, key);
    fluxipc_json_int(j, val);
}

void fluxipc_json_kv_num(fluxipc_json_t *j, const char *key, double val)
{
    fluxipc_json_key(j, key);
    fluxipc_json_num(j, val);
}

void fluxipc_json_kv_bool(fluxipc_json_t *j, const char *key, int val)
{
    fluxipc_json_key(j, key);
    fluxipc_json_bool(j, val);
}

void fluxipc_json_kv_null(fluxipc_json_t *j, const char *key)
{
    fluxipc_json_key(j, key);
    fluxipc_json_null(j);
}

void fluxipc_json_raw(fluxipc_json_t *j, const char *json)
{
    if (!j || j->failed) return;
    j_sep(j);
    j_put_raw(j, json, json ? strlen(json) : 0);
    j_done(j);
}

size_t fluxipc_json_finish(fluxipc_json_t *j)
{
    if (!j || j->failed || j->depth != 0) return 0;
    if (j->p < j->end) *j->p = '\0';   /* convenience, not counted */
    return (size_t)(j->p - j->base);
}
