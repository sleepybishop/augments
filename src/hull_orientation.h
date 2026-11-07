#ifndef HULL_ORIENTATION_H
#define HULL_ORIENTATION_H

#include <float.h>
#include <math.h>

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
static inline int hull_orientation(double ax, double ay, double bx, double by, double cx, double cy)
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

#endif
