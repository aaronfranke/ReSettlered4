/* Enough JSON for the configs in config/: objects keep their keys in file order. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "recomp.h"

typedef struct {
    const char *p;
    char *err;
    size_t errsz;
    bool failed;
} Parser;

static void fail(Parser *ps, const char *what)
{
    if (!ps->failed)
        snprintf(ps->err, ps->errsz, "%s near '%.20s'", what, ps->p);
    ps->failed = true;
}

static void skip_ws(Parser *ps)
{
    while (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\n' || *ps->p == '\r')
        ps->p++;
}

static void put_utf8(Buf *b, unsigned c)
{
    char s[4];
    if (c < 0x80) {
        s[0] = (char)c;
        buf_addn(b, s, 1);
    } else if (c < 0x800) {
        s[0] = (char)(0xC0 | c >> 6);
        s[1] = (char)(0x80 | (c & 0x3F));
        buf_addn(b, s, 2);
    } else if (c < 0x10000) {
        s[0] = (char)(0xE0 | c >> 12);
        s[1] = (char)(0x80 | ((c >> 6) & 0x3F));
        s[2] = (char)(0x80 | (c & 0x3F));
        buf_addn(b, s, 3);
    } else {
        s[0] = (char)(0xF0 | c >> 18);
        s[1] = (char)(0x80 | ((c >> 12) & 0x3F));
        s[2] = (char)(0x80 | ((c >> 6) & 0x3F));
        s[3] = (char)(0x80 | (c & 0x3F));
        buf_addn(b, s, 4);
    }
}

static bool parse_hex4(Parser *ps, unsigned *out)
{
    unsigned value = 0;
    for (int i = 0; i < 4; i++) {
        char h = *ps->p;
        int d;
        if (h >= '0' && h <= '9')
            d = h - '0';
        else if ((h | 0x20) >= 'a' && (h | 0x20) <= 'f')
            d = (h | 0x20) - 'a' + 10;
        else {
            fail(ps, "bad or short unicode escape");
            return false;
        }
        value = value * 16 + (unsigned)d;
        ps->p++;
    }
    *out = value;
    return true;
}

static void parse_unicode_escape(Parser *ps, Buf *b)
{
    unsigned high, low;
    if (!parse_hex4(ps, &high))
        return;
    if (high >= 0xd800 && high <= 0xdbff) {
        if (ps->p[0] != '\\' || ps->p[1] != 'u') {
            fail(ps, "expected a low unicode surrogate");
            return;
        }
        ps->p += 2;
        if (!parse_hex4(ps, &low))
            return;
        if (low < 0xdc00 || low > 0xdfff) {
            fail(ps, "expected a low unicode surrogate");
            return;
        }
        high = 0x10000 + ((high - 0xd800) << 10) + (low - 0xdc00);
    } else if (high >= 0xdc00 && high <= 0xdfff) {
        fail(ps, "unexpected low unicode surrogate");
        return;
    }
    put_utf8(b, high);
}

static char *parse_string(Parser *ps)
{
    Buf b = {0};
    buf_add(&b, "");
    ps->p++;
    while (!ps->failed && *ps->p && *ps->p != '"') {
        if (*ps->p == '\\') {
            ps->p++;
            if (!*ps->p) {
                fail(ps, "unterminated escape");
                break;
            }
            char c = *ps->p++;
            switch (c) {
            case 'n': buf_add(&b, "\n"); break;
            case 't': buf_add(&b, "\t"); break;
            case 'r': buf_add(&b, "\r"); break;
            case 'b': buf_add(&b, "\b"); break;
            case 'f': buf_add(&b, "\f"); break;
            case 'u': parse_unicode_escape(ps, &b); break;
            default: buf_addn(&b, &c, 1); break;
            }
        } else {
            buf_addn(&b, ps->p++, 1);
        }
    }
    if (*ps->p == '"')
        ps->p++;
    else
        fail(ps, "unterminated string");
    return b.s;
}

static Json *parse_value(Parser *ps);

static void add_item(Json *j, char *key, Json *v)
{
    j->items = xrealloc(j->items, (j->n + 1) * sizeof *j->items);
    j->items[j->n] = v;
    if (j->type == J_OBJ) {
        j->keys = xrealloc(j->keys, (j->n + 1) * sizeof *j->keys);
        j->keys[j->n] = key;
    }
    j->n++;
}

static Json *parse_value(Parser *ps)
{
    skip_ws(ps);
    Json *j = xcalloc(1, sizeof *j);
    char c = *ps->p;
    if (c == '{' || c == '[') {
        j->type = c == '{' ? J_OBJ : J_ARR;
        char close = c == '{' ? '}' : ']';
        ps->p++;
        skip_ws(ps);
        if (*ps->p == close) {
            ps->p++;
            return j;
        }
        for (;;) {
            char *key = NULL;
            if (j->type == J_OBJ) {
                skip_ws(ps);
                if (*ps->p != '"') {
                    fail(ps, "expected a key");
                    return j;
                }
                key = parse_string(ps);
                skip_ws(ps);
                if (ps->failed || *ps->p != ':') {
                    free(key);
                    fail(ps, "expected ':'");
                    return j;
                }
                ps->p++;
            }
            add_item(j, key, parse_value(ps));
            if (ps->failed)
                return j;
            skip_ws(ps);
            if (*ps->p == ',') {
                ps->p++;
                continue;
            }
            if (*ps->p == close) {
                ps->p++;
                return j;
            }
            fail(ps, "expected ',' or a closing bracket");
            return j;
        }
    }
    if (c == '"') {
        j->type = J_STR;
        j->str = parse_string(ps);
        return j;
    }
    if (!strncmp(ps->p, "true", 4) || !strncmp(ps->p, "false", 5)) {
        j->type = J_BOOL;
        j->b = c == 't';
        ps->p += j->b ? 4 : 5;
        return j;
    }
    if (!strncmp(ps->p, "null", 4)) {
        ps->p += 4;
        return j;
    }
    char *end;
    j->num = strtod(ps->p, &end);
    if (end == ps->p)
        fail(ps, "unexpected character");
    j->type = J_NUM;
    ps->p = end;
    return j;
}

Json *json_parse(const char *text, char *err, size_t errsz)
{
    Parser ps = {text, err, errsz, false};
    Json *j = parse_value(&ps);
    if (ps.failed) {
        json_free(j);
        return NULL;
    }
    return j;
}

const Json *json_get(const Json *obj, const char *key)
{
    if (!obj || obj->type != J_OBJ)
        return NULL;
    for (size_t i = 0; i < obj->n; i++)
        if (!strcmp(obj->keys[i], key))
            return obj->items[i];
    return NULL;
}

void json_free(Json *j)
{
    if (!j)
        return;
    for (size_t i = 0; i < j->n; i++) {
        json_free(j->items[i]);
        if (j->keys)
            free(j->keys[i]);
    }
    free(j->items);
    free(j->keys);
    free(j->str);
    free(j);
}

int64_t json_int(const Json *j)
{
    if (!j)
        rc_fatal("config: missing number");
    if (j->type == J_STR) {
        char *end;
        long long v = strtoll(j->str, &end, 0);
        if (*end || end == j->str)
            rc_fatal("config: '%s' is not a number", j->str);
        return v;
    }
    if (j->type == J_NUM)
        return (int64_t)j->num;
    rc_fatal("config: expected a number");
}
