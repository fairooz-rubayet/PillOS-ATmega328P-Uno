/*
 * PillOS tiny integer expression evaluator (portable C, host-testable)
 *
 * Grammar:
 *   expr   := term (('+' | '-') term)*
 *   term   := factor (('*' | '/' | '%') factor)*
 *   factor := number | '(' expr ')' | ('-' | '+') factor
 *
 * Returns 0 and stores the result on success, -1 on any error
 * (syntax error, trailing junk, division/modulo by zero, overflow).
 */
#ifndef PILLOS_CALC_H
#define PILLOS_CALC_H

#include <stdint.h>

int calc_eval(const char *expr, int32_t *out);

#endif /* PILLOS_CALC_H */
