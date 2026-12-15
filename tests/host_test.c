/*
 * PillOS host tests for the portable modules (calc + ringbuf).
 *
 * These two modules have no target dependencies on purpose, so they can
 * be tested on any PC. Build & run with any hosted C compiler:
 *
 *   gcc -std=c11 -Wall -Wextra -I firmware \
 *       tests/host_test.c firmware/calc.c -o host_test && ./host_test
 *   (MSVC: cl /W4 /I firmware tests\host_test.c firmware\calc.c)
 *
 * Exit code 0 = all passed.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "calc.h"
#include "ringbuf.h"

static int checks;
static int failures;

#define CHECK(cond, msg) do {                                       \
    checks++;                                                       \
    if (!(cond)) {                                                  \
        failures++;                                                 \
        printf("FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg));        \
    }                                                               \
} while (0)

static void expect_calc(const char *expr, int32_t want)
{
    int32_t got = 0;
    int rc = calc_eval(expr, &got);
    checks++;
    if (rc != 0 || got != want) {
        failures++;
        printf("FAIL calc \"%s\": rc=%d got=%ld want=%ld\n",
               expr, rc, (long)got, (long)want);
    }
}

static void expect_calc_error(const char *expr)
{
    int32_t got = 0;
    checks++;
    if (calc_eval(expr, &got) == 0) {
        failures++;
        printf("FAIL calc \"%s\": expected error, got %ld\n", expr, (long)got);
    }
}

static void test_calc(void)
{
    expect_calc("2+3", 5);
    expect_calc("2+3*4", 14);            /* precedence */
    expect_calc("(2+3)*4", 20);          /* parentheses */
    expect_calc("10/3", 3);              /* integer division truncates */
    expect_calc("10%3", 1);
    expect_calc("-5+8", 3);              /* unary minus */
    expect_calc("--5", 5);
    expect_calc("  12 + 30 ", 42);       /* whitespace */
    expect_calc("0x1F+1", 32);           /* hex literal */
    expect_calc("2*(3+4*(5-2))", 30);
    expect_calc("100-1-2-3", 94);        /* left associativity */
    expect_calc("7", 7);
    expect_calc("-(3+4)", -7);
    expect_calc("8/2/2", 2);

    expect_calc_error("1/0");            /* division by zero */
    expect_calc_error("1%0");            /* modulo by zero */
    expect_calc_error("2+");             /* truncated expression */
    expect_calc_error("");               /* empty */
    expect_calc_error("(2+3");           /* unbalanced paren */
    expect_calc_error("2 3");            /* trailing junk */
    expect_calc_error("abc");            /* no digits */
    expect_calc_error("2147483647+1");   /* overflow caught, not wrapped */
    expect_calc_error("999999999999");   /* literal overflow */
}

static void test_ringbuf(void)
{
    uint8_t storage[8];
    ringbuf_t rb;
    ringbuf_init(&rb, storage, sizeof(storage));

    CHECK(ringbuf_is_empty(&rb) == 1, "fresh buffer is empty");
    CHECK(ringbuf_pop(&rb) == -1, "pop from empty gives -1");

    CHECK(ringbuf_push(&rb, 'a') == 1, "push a");
    CHECK(ringbuf_push(&rb, 'b') == 1, "push b");
    CHECK(ringbuf_count(&rb) == 2, "count is 2");
    CHECK(ringbuf_pop(&rb) == 'a', "FIFO order: a");
    CHECK(ringbuf_pop(&rb) == 'b', "FIFO order: b");
    CHECK(ringbuf_is_empty(&rb) == 1, "empty after draining");

    /* Wrap-around: fill to capacity (size-1 usable), drain half,
     * refill, make sure head/tail wrap cleanly. */
    for (int i = 0; i < 7; i++) {
        CHECK(ringbuf_push(&rb, (uint8_t)('0' + i)) == 1, "fill cycle");
    }
    CHECK(ringbuf_push(&rb, 'X') == 0, "full buffer rejects push");
    CHECK(ringbuf_count(&rb) == 7, "count stays 7 when full");

    CHECK(ringbuf_pop(&rb) == '0', "wrap drain 0");
    CHECK(ringbuf_pop(&rb) == '1', "wrap drain 1");
    CHECK(ringbuf_push(&rb, '7') == 1, "push after wrap");
    CHECK(ringbuf_push(&rb, '8') == 1, "push after wrap 2");
    const char *want = "2345678";
    for (int i = 0; want[i] != '\0'; i++) {
        int got = ringbuf_pop(&rb);
        CHECK(got == want[i], "wrapped FIFO order preserved");
    }
    CHECK(ringbuf_is_empty(&rb) == 1, "empty after wrap drain");
}

int main(void)
{
    test_calc();
    test_ringbuf();

    printf("%d checks, %d failures\n", checks, failures);
    if (failures == 0) {
        printf("ALL TESTS PASSED\n");
        return 0;
    }
    printf("TESTS FAILED\n");
    return 1;
}
