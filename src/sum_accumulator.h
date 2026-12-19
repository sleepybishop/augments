#ifndef SUM_ACCUMULATOR_H
#define SUM_ACCUMULATOR_H

/* finite double subtotal with a nonnegative extra exponent for intermediate overflow;
 * ordinary floating-point rounding still applies */
typedef struct sum_accumulator {
    double fraction;
    int exponent;
} sum_accumulator;

#endif
