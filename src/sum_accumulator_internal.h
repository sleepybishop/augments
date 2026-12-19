#ifndef SUM_ACCUMULATOR_INTERNAL_H
#define SUM_ACCUMULATOR_INTERNAL_H

#include <float.h>
#include <math.h>
#include "sum_accumulator.h"

/* fraction * 2^exponent, with exponent zero for every native subtotal;
 * keep ordinary additions in binary64 so rounding matches hardware */
static inline sum_accumulator sum_value(double value)
{
    return (sum_accumulator){.fraction = value, .exponent = 0};
}

/* test the represented value before scaling: directed overflow can return
 * DBL_MAX, so isfinite(ldexp(...)) does not establish representability */
static inline int sum_fits_native(sum_accumulator value)
{
    if (value.fraction == 0)
        return 1;
    int exponent, max_exponent;
    double fraction = frexp(fabs(value.fraction), &exponent);
    double max_fraction = frexp(DBL_MAX, &max_exponent);
    /* subtract first to avoid overflowing an exponent sum */
    int available = max_exponent - exponent;
    return value.exponent < available || (value.exponent == available && fraction <= max_fraction);
}

static inline sum_accumulator sum_add_native(double a, double b)
{
    double total = a + b;
    if (fabs(total) < DBL_MAX)
        return sum_value(total);
    /* overflow may saturate at a finite endpoint under directed rounding;
     * halve before adding to expose it while preserving native rounding */
    double half = a * 0.5 + b * 0.5;
    if (isfinite(total) && fabs(half) <= DBL_MAX * 0.5)
        return sum_value(total);
    return (sum_accumulator){.fraction = half, .exponent = 1};
}

static inline sum_accumulator sum_combine_scaled(sum_accumulator a, sum_accumulator b)
{
    if (a.exponent < b.exponent) {
        sum_accumulator tmp = a;
        a = b;
        b = tmp;
    }
    double bf = ldexp(b.fraction, b.exponent - a.exponent);
    /* a scaled-away addend still determines directed rounding; keeping its
     * sign with the smallest nonzero value preserves direction without affecting nearest */
    if (bf == 0 && b.fraction != 0)
        bf = nextafter(0.0, b.fraction);
    sum_accumulator result = sum_add_native(a.fraction, bf);
    result.exponent += a.exponent;
    /* return to native arithmetic as soon as the extended subtotal fits */
    if (sum_fits_native(result))
        return sum_value(ldexp(result.fraction, result.exponent));
    return result;
}

static inline sum_accumulator sum_combine(sum_accumulator a, sum_accumulator b)
{
    if (a.exponent || b.exponent)
        return sum_combine_scaled(a, b);
    return sum_add_native(a.fraction, b.fraction);
}

static inline double sum_double(sum_accumulator value)
{
    return value.exponent == 0 ? value.fraction : ldexp(value.fraction, value.exponent);
}

/* compare without projecting an overflowing subtotal to infinity */
static inline int sum_greater(sum_accumulator a, sum_accumulator b)
{
    if (a.exponent == 0 && b.exponent == 0)
        return a.fraction > b.fraction;
    int ae, be;
    double af = frexp(a.fraction, &ae);
    double bf = frexp(b.fraction, &be);
    if (af == 0 || bf == 0 || signbit(af) != signbit(bf))
        return af > bf;
    ae += a.exponent;
    be += b.exponent;
    if (ae != be)
        return af > 0 ? ae > be : ae < be;
    return af > bf;
}

static inline sum_accumulator sum_max(sum_accumulator a, sum_accumulator b)
{
    return sum_greater(a, b) ? a : b;
}

#endif
