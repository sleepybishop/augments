#include <float.h>
#include <stdio.h>
#include <string.h>

#include "src/dynamic_hull.h"
#include "src/hull_orientation.h"
#include "src/incremental_hull.h"

typedef struct point {
    double x, y;
} point;

static int failures;

static void fail(const char *name, int permutation, const char *operation)
{
    fprintf(stderr, "FAIL: %s, permutation %d, %s\n", name, permutation, operation);
    failures++;
}

static void check_incremental(inc_hull_tree *tree, const point *points, unsigned mask, const char *name, int permutation)
{
    inc_hull_node *node = RB_MIN(inc_hull_rb, &tree->rbt);
    for (int i = 0; i < 3; i++) {
        if (!(mask & (1u << i)))
            continue;
        if (!node || node->x != points[i].x || node->y != points[i].y) {
            fail(name, permutation, "incremental hull vertices");
            return;
        }
        node = RB_NEXT(inc_hull_rb, &tree->rbt, node);
    }
    if (node)
        fail(name, permutation, "incremental hull has extra vertices");
}

static void check_dynamic(dyn_hull_tree *tree, const point *points, unsigned mask, const char *name, int permutation,
                          const char *operation)
{
    FILE *output = tmpfile();
    if (!output) {
        fail(name, permutation, "opening hull output");
        return;
    }
    dyn_hull_query(tree, output);
    rewind(output);
    char actual[1024], expected[1024];
    for (int i = 0; i < 3; i++) {
        if (!(mask & (1u << i)))
            continue;
        snprintf(expected, sizeof(expected), "%.1f %.1f\n", points[i].x, points[i].y);
        if (!fgets(actual, sizeof(actual), output) || strcmp(actual, expected) != 0) {
            fail(name, permutation, operation);
            fclose(output);
            return;
        }
    }
    if (fgets(actual, sizeof(actual), output))
        fail(name, permutation, operation);
    fclose(output);
}

static void check_triangle(const char *name, const point *points, int keep_middle)
{
    static const int permutations[][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    unsigned mask = keep_middle ? 7 : 5;
    for (int order = 0; order < 6; order++) {
        inc_hull_tree incremental;
        dyn_hull_tree dynamic;
        inc_hull_node inc_nodes[3];
        dyn_hull_node dyn_nodes[3];
        inc_hull_init(&incremental);
        dyn_hull_init(&dynamic);
        for (int i = 0; i < 3; i++) {
            int index = permutations[order][i];
            inc_hull_insert(&incremental, &inc_nodes[index], points[index].x, points[index].y);
            dyn_hull_insert(&dynamic, &dyn_nodes[index], points[index].x, points[index].y);
        }
        check_incremental(&incremental, points, mask, name, order);
        check_dynamic(&dynamic, points, mask, name, order, "dynamic insertion");

        dyn_hull_remove(&dynamic, points[1].x, points[1].y);
        check_dynamic(&dynamic, points, 5, name, order, "dynamic middle deletion");
        dyn_hull_insert(&dynamic, &dyn_nodes[1], points[1].x, points[1].y);
        check_dynamic(&dynamic, points, mask, name, order, "dynamic middle reinsertion");

        /* swallowed middle point must reappear when its left neighbor is removed */
        dyn_hull_remove(&dynamic, points[0].x, points[0].y);
        check_dynamic(&dynamic, points, 6, name, order, "dynamic left deletion");
        dyn_hull_remove(&dynamic, points[2].x, points[2].y);
        check_dynamic(&dynamic, points, 2, name, order, "dynamic right deletion");
        dyn_hull_remove(&dynamic, points[1].x, points[1].y);
        check_dynamic(&dynamic, points, 0, name, order, "dynamic final deletion");
    }
}

int main(void)
{
    check_triangle("overflowing products", (point[]){{0, 0}, {1e200, 1e200}, {2e200, 0}}, 1);
    check_triangle("large y with ordinary x", (point[]){{-1e10, 0}, {0, 1e300}, {1e10, 0}}, 1);
    check_triangle("overflowing x difference", (point[]){{-DBL_MAX, 0}, {0, DBL_MAX}, {DBL_MAX, 0}}, 1);
    check_triangle("overflowing y difference", (point[]){{-1, -DBL_MAX}, {0, DBL_MAX}, {1, -DBL_MAX}}, 1);
    check_triangle("overflowing tolerance sum", (point[]){{0, 0}, {1e154, 1e154}, {1.5e154, 1e154}}, 1);
    check_triangle("subnormal products", (point[]){{0, 0}, {DBL_TRUE_MIN, DBL_TRUE_MIN}, {2 * DBL_TRUE_MIN, 0}}, 1);
    check_triangle("mixed coordinate scales", (point[]){{0, 0}, {DBL_TRUE_MIN, DBL_TRUE_MIN}, {DBL_MAX, 0}}, 1);
    check_triangle("large collinear points", (point[]){{-DBL_MAX, -DBL_MAX}, {0, 0}, {DBL_MAX, DBL_MAX}}, 0);
    check_triangle("inside relative tolerance", (point[]){{0, 0}, {1, 1 + 1e-13}, {2, 2}}, 0);
    check_triangle("outside relative tolerance", (point[]){{0, 0}, {1, 1 + 1e-10}, {2, 2}}, 1);
    check_triangle("ordinary collinear points", (point[]){{0, 0}, {5, 5}, {10, 10}}, 0);

    /* independent difference scaling preserves tiny nonzero turn components */
    if (hull_orientation(0, 0, DBL_TRUE_MIN, 0, DBL_MAX, DBL_TRUE_MIN) != 1 ||
        hull_orientation(0, 0, DBL_MAX, DBL_TRUE_MIN, DBL_TRUE_MIN, 0) != -1)
        fail("independently scaled differences", 0, "orientation sign");

    if (failures)
        return 1;
    puts("hull regressions passed");
    return 0;
}
