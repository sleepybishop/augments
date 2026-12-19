#ifndef HULL_ORIENTATION_H
#define HULL_ORIENTATION_H

#include <float.h>
#include <math.h>
#include <stdint.h>

typedef struct hull_scaled {
    double fraction;
    int exponent;
} hull_scaled;

/* keep differences representable when coordinates near DBL_MAX have opposite signs */
static inline hull_scaled hull_difference(double b, double a)
{
    int shift = 0;
    if (fabs(a) > DBL_MAX / 2 || fabs(b) > DBL_MAX / 2) {
        a *= 0.5;
        b *= 0.5;
        shift = 1;
    }
    hull_scaled result;
    result.fraction = frexp(b - a, &result.exponent);
    result.exponent += shift;
    return result;
}

/* return orientation of three finite points within relative tolerance */
static inline int hull_orientation_at(double ax, double ay, double bx, double by, double cx, double cy)
{
    hull_scaled ab_x = hull_difference(bx, ax);
    hull_scaled ab_y = hull_difference(by, ay);
    hull_scaled ac_x = hull_difference(cx, ax);
    hull_scaled ac_y = hull_difference(cy, ay);

    double left = ab_x.fraction * ac_y.fraction;
    double right = ab_y.fraction * ac_x.fraction;
    int left_exponent = ab_x.exponent + ac_y.exponent;
    int right_exponent = ab_y.exponent + ac_x.exponent;
    if (left == 0 && right == 0)
        return 0;

    /* align both terms to the larger exponent so subtraction cannot overflow */
    int exponent;
    if (left == 0)
        exponent = right_exponent;
    else if (right == 0 || left_exponent > right_exponent)
        exponent = left_exponent;
    else
        exponent = right_exponent;
    left = ldexp(left, left_exponent - exponent);
    right = ldexp(right, right_exponent - exponent);
    double cross = left - right;
    double tolerance = 1e-12 * (fabs(left) + fabs(right));
    return cross > tolerance ? 1 : cross < -tolerance ? -1 : 0;
}

/* canonical origin makes rounding and tolerance permutation invariant;
 * the middle point also avoids subtracting nearby points from a distant endpoint */
static inline int hull_orientation(double ax, double ay, double bx, double by, double cx, double cy)
{
    double x[3] = {ax, bx, cx}, y[3] = {ay, by, cy};
    int sign = 1;
    for (int i = 1; i < 3; i++) {
        for (int j = i; j > 0 && (x[j] < x[j - 1] || (x[j] == x[j - 1] && y[j] < y[j - 1])); j--) {
            double tmp = x[j];
            x[j] = x[j - 1];
            x[j - 1] = tmp;
            tmp = y[j];
            y[j] = y[j - 1];
            y[j - 1] = tmp;
            sign = -sign;
        }
    }
    return sign * hull_orientation_at(x[1], y[1], x[2], y[2], x[0], y[0]);
}

/* accumulate the six signed determinant products exactly when the fast test
 * cannot distinguish a small turn from collinearity; 24-bit digits keep sums in int32_t */
enum {
    HULL_DIGIT_WIDTH = FLT_RADIX == 2 ? 24 : 1,
    HULL_LOW_DIGIT = 2 * (DBL_MIN_EXP - DBL_MANT_DIG) / HULL_DIGIT_WIDTH - 1,
    HULL_DIGITS = 2 * DBL_MAX_EXP / HULL_DIGIT_WIDTH - HULL_LOW_DIGIT + 2
};

/* C11 enum constants must fit int, which may be only 16 bits */
#define HULL_DIGIT_BASE (FLT_RADIX == 2 ? INT32_C(16777216) : FLT_RADIX)

static inline void hull_add_term(int32_t *digits, double value, int exponent)
{
    int i = exponent / HULL_DIGIT_WIDTH - HULL_LOW_DIGIT;
    value = scalbn(value, exponent % HULL_DIGIT_WIDTH);
    while (value != 0) {
        int32_t digit = (int32_t)value;
        digits[i--] += digit;
        value = (value - digit) * HULL_DIGIT_BASE;
    }
}

static inline void hull_add_product(int32_t *digits, double x, double y)
{
    if (x == 0 || y == 0)
        return;
    int ex = ilogb(x) + 1, ey = ilogb(y) + 1;
    x = scalbn(x, -ex);
    y = scalbn(y, -ey);
    double product = x * y;
    hull_add_term(digits, product, ex + ey);
    hull_add_term(digits, fma(x, y, -product), ex + ey);
}

static inline int hull_orientation_exact(double ax, double ay, double bx, double by, double cx, double cy)
{
    int32_t digits[HULL_DIGITS] = {0};
    hull_add_product(digits, ax, by);
    hull_add_product(digits, bx, cy);
    hull_add_product(digits, cx, ay);
    hull_add_product(digits, -ax, cy);
    hull_add_product(digits, -bx, ay);
    hull_add_product(digits, -cx, by);
    int32_t carry = 0;
    int nonzero = 0;
    for (int i = 0; i < HULL_DIGITS; i++) {
        int32_t value = digits[i] + carry;
        carry = value / HULL_DIGIT_BASE;
        int32_t remainder = value % HULL_DIGIT_BASE;
        if (remainder < 0)
            carry--; /* floor division leaves a nonnegative digit */
        if (remainder != 0)
            nonzero = 1;
    }
    return carry < 0 ? -1 : (carry > 0 || nonzero);
}

static inline int hull_orientation_strict(double ax, double ay, double bx, double by, double cx, double cy)
{
    /* exact axis-aligned collinearity is common and needs no accumulator */
    if ((ay == by && by == cy) || (ax == bx && bx == cx))
        return 0;
    int sign = hull_orientation(ax, ay, bx, by, cx, cy);
    if (sign != 0)
        return sign;
#if FLT_RADIX == 2 && DBL_MANT_DIG >= 3
    /* bounded integer coordinates give exact differences, products, and subtraction */
    const int precision_bound = (DBL_MANT_DIG - 3) / 2;
    const int range_bound = (DBL_MAX_EXP - 4) / 2;
    const double limit = scalbn(1.0, precision_bound < range_bound ? precision_bound : range_bound);
    if (fabs(ax) <= limit && fabs(ay) <= limit && fabs(bx) <= limit && fabs(by) <= limit && fabs(cx) <= limit &&
        fabs(cy) <= limit && trunc(ax) == ax && trunc(ay) == ay && trunc(bx) == bx && trunc(by) == by && trunc(cx) == cx &&
        trunc(cy) == cy) {
        double det = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
        return (det > 0) - (det < 0);
    }
#endif
    return hull_orientation_exact(ax, ay, bx, by, cx, cy);
}

#endif
