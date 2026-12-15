/*
 * PillOS tiny integer expression evaluator - see calc.h
 * Recursive descent over the string with a cursor. int64 intermediates
 * keep overflow detectable instead of silently wrapping.
 */
#include "calc.h"
#include <stddef.h>

typedef struct {
    const char *p;
    int error;
} parser_t;

static void skip_ws(parser_t *ps)
{
    while (*ps->p == ' ' || *ps->p == '\t') {
        ps->p++;
    }
}

static int64_t parse_expr(parser_t *ps);

static int64_t parse_factor(parser_t *ps)
{
    skip_ws(ps);

    if (*ps->p == '-') {
        ps->p++;
        return -parse_factor(ps);
    }
    if (*ps->p == '+') {
        ps->p++;
        return parse_factor(ps);
    }
    if (*ps->p == '(') {
        ps->p++;
        int64_t v = parse_expr(ps);
        skip_ws(ps);
        if (*ps->p != ')') {
            ps->error = 1;
            return 0;
        }
        ps->p++;
        return v;
    }

    /* Decimal number (also accepts 0x hex for the embedded crowd). */
    int64_t value = 0;
    int digits = 0;
    if (ps->p[0] == '0' && (ps->p[1] == 'x' || ps->p[1] == 'X')) {
        ps->p += 2;
        while ((*ps->p >= '0' && *ps->p <= '9') ||
               (*ps->p >= 'a' && *ps->p <= 'f') ||
               (*ps->p >= 'A' && *ps->p <= 'F')) {
            int d;
            if (*ps->p >= '0' && *ps->p <= '9')      d = *ps->p - '0';
            else if (*ps->p >= 'a' && *ps->p <= 'f') d = *ps->p - 'a' + 10;
            else                                     d = *ps->p - 'A' + 10;
            value = value * 16 + d;
            if (value > 2147483647LL) { ps->error = 1; return 0; }
            ps->p++;
            digits++;
        }
    } else {
        while (*ps->p >= '0' && *ps->p <= '9') {
            value = value * 10 + (*ps->p - '0');
            if (value > 2147483647LL) { ps->error = 1; return 0; }
            ps->p++;
            digits++;
        }
    }

    if (digits == 0) {
        ps->error = 1;
        return 0;
    }
    return value;
}

static int64_t parse_term(parser_t *ps)
{
    int64_t lhs = parse_factor(ps);
    if (ps->error) {
        return 0;
    }
    for (;;) {
        skip_ws(ps);
        char op = *ps->p;
        if (op != '*' && op != '/' && op != '%') {
            return lhs;
        }
        ps->p++;
        int64_t rhs = parse_factor(ps);
        if (ps->error) {
            return 0;
        }
        if (op == '*') {
            lhs = lhs * rhs;
        } else {
            if (rhs == 0) { /* division / modulo by zero */
                ps->error = 1;
                return 0;
            }
            lhs = (op == '/') ? (lhs / rhs) : (lhs % rhs);
        }
        if (lhs > 2147483647LL || lhs < -2147483647LL - 1LL) {
            ps->error = 1;
            return 0;
        }
    }
}

static int64_t parse_expr(parser_t *ps)
{
    int64_t lhs = parse_term(ps);
    if (ps->error) {
        return 0;
    }
    for (;;) {
        skip_ws(ps);
        char op = *ps->p;
        if (op != '+' && op != '-') {
            return lhs;
        }
        ps->p++;
        int64_t rhs = parse_term(ps);
        if (ps->error) {
            return 0;
        }
        lhs = (op == '+') ? (lhs + rhs) : (lhs - rhs);
        if (lhs > 2147483647LL || lhs < -2147483647LL - 1LL) {
            ps->error = 1;
            return 0;
        }
    }
}

int calc_eval(const char *expr, int32_t *out)
{
    if (expr == NULL || out == NULL) {
        return -1;
    }
    parser_t ps;
    ps.p = expr;
    ps.error = 0;

    int64_t v = parse_expr(&ps);
    if (ps.error) {
        return -1;
    }
    skip_ws(&ps);
    if (*ps.p != '\0') {
        return -1; /* trailing junk */
    }
    if (v > 2147483647LL || v < -2147483647LL - 1LL) {
        return -1;
    }
    *out = (int32_t)v;
    return 0;
}
