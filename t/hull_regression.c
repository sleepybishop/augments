#include <float.h>
#include <stdio.h>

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

static void check_incremental(inc_hull_tree *tree, const point *points, int count, unsigned mask, const char *name, int permutation)
{
    inc_hull_node *node = RB_MIN(inc_hull_rb, &tree->rbt);
    for (int i = 0; i < count; i++) {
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

typedef struct hull_vertices {
    point vertices[4];
    size_t count;
} hull_vertices;

static void collect_vertex(dyn_hull_node *node, void *arg)
{
    hull_vertices *hull = arg;
    if (hull->count < sizeof(hull->vertices) / sizeof(hull->vertices[0]))
        hull->vertices[hull->count] = (point){node->x, node->y};
    hull->count++;
}

/* return bitmask of visited input points, or ~0u for invalid order/extras */
static unsigned dynamic_mask(dyn_hull_tree *tree, const point *points, int count)
{
    hull_vertices hull = {0};
    dyn_hull_foreach(tree, collect_vertex, &hull);
    unsigned mask = 0;
    size_t index = 0;
    for (int i = 0; i < count && index < hull.count; i++) {
        if (hull.vertices[index].x == points[i].x && hull.vertices[index].y == points[i].y) {
            mask |= 1u << i;
            index++;
        }
    }
    return index == hull.count ? mask : ~0u;
}

static void check_dynamic(dyn_hull_tree *tree, const point *points, unsigned mask, const char *name, int permutation,
                          const char *operation)
{
    if (dynamic_mask(tree, points, 3) != mask)
        fail(name, permutation, operation);
}

static const int permutations[][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};

enum middle_vertex { COLLINEAR, UPPER_VERTEX, NEAR_COLLINEAR_UPPER_VERTEX };

static void check_triangle(const char *name, const point *points, enum middle_vertex middle)
{
    unsigned mask = middle == UPPER_VERTEX ? 7 : 5;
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
        check_incremental(&incremental, points, 3, middle == COLLINEAR ? 5 : 7, name, order);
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

static void check_near_collinear_chain(const char *name, const point points[4], unsigned after_deletion)
{
    unsigned reference = 0;
    /* choose the last point, then permute the other three */
    for (int last = 0; last < 4; last++) {
        for (int order = 0; order < 6; order++) {
            dyn_hull_tree tree;
            dyn_hull_node nodes[4];
            inc_hull_tree incremental;
            inc_hull_node inc_nodes[4];
            dyn_hull_init(&tree);
            inc_hull_init(&incremental);
            for (int i = 0; i < 4; i++) {
                int j = i == 3 ? last : permutations[order][i];
                if (i < 3 && j >= last)
                    j++;
                dyn_hull_insert(&tree, &nodes[j], points[j].x, points[j].y);
                inc_hull_insert(&incremental, &inc_nodes[j], points[j].x, points[j].y);
            }
            /* all four points are strict upper-boundary vertices in both fixtures */
            check_incremental(&incremental, points, 4, 0xfu, name, last * 6 + order);
            unsigned mask = dynamic_mask(&tree, points, 4);
            /* at least one middle point lies outside tolerance of the endpoint chord */
            if (mask != 0xbu && mask != 0xdu && mask != 0xfu)
                fail(name, last * 6 + order, "lost vertices outside tolerance");
            if (last == 0 && order == 0)
                reference = mask;
            if (mask != reference)
                fail(name, last * 6 + order, "insertion order changed the boundary");
            dyn_hull_remove(&tree, points[1].x, points[1].y);
            if (dynamic_mask(&tree, points, 4) != after_deletion)
                fail(name, last * 6 + order, "middle deletion");
            dyn_hull_insert(&tree, &nodes[1], points[1].x, points[1].y);
            if (dynamic_mask(&tree, points, 4) != reference)
                fail(name, last * 6 + order, "reinsertion changed the boundary");
            dyn_hull_destroy(&tree);
        }
    }
}

int main(void)
{
    check_near_collinear_chain("near-collinear chain",
                               (point[]){{0, 0}, {1, 2000000000003}, {2, 4000000000003}, {3, 6000000000000}}, 0xdu);
    check_near_collinear_chain("successive near-collinear turns",
                               (point[]){{0, 0}, {1, 2200000000003}, {2, 4400000000002}, {3, 6600000000000}}, 0x9u);
    check_triangle("overflowing products", (point[]){{0, 0}, {1e200, 1e200}, {2e200, 0}}, UPPER_VERTEX);
    check_triangle("large y with ordinary x", (point[]){{-1e10, 0}, {0, 1e300}, {1e10, 0}}, UPPER_VERTEX);
    check_triangle("overflowing x difference", (point[]){{-DBL_MAX, 0}, {0, DBL_MAX}, {DBL_MAX, 0}}, UPPER_VERTEX);
    check_triangle("overflowing y difference", (point[]){{-1, -DBL_MAX}, {0, DBL_MAX}, {1, -DBL_MAX}}, UPPER_VERTEX);
    check_triangle("overflowing tolerance sum", (point[]){{0, 0}, {1e154, 1e154}, {1.5e154, 1e154}}, UPPER_VERTEX);
    check_triangle("subnormal products", (point[]){{0, 0}, {DBL_TRUE_MIN, DBL_TRUE_MIN}, {2 * DBL_TRUE_MIN, 0}}, UPPER_VERTEX);
    check_triangle("mixed coordinate scales", (point[]){{0, 0}, {DBL_TRUE_MIN, DBL_TRUE_MIN}, {DBL_MAX, 0}}, UPPER_VERTEX);
    check_triangle("large collinear points", (point[]){{-DBL_MAX, -DBL_MAX}, {0, 0}, {DBL_MAX, DBL_MAX}}, COLLINEAR);
    check_triangle("inside relative tolerance", (point[]){{0, 0}, {1, 1 + 1e-13}, {2, 2}}, NEAR_COLLINEAR_UPPER_VERTEX);
    check_triangle("outside relative tolerance", (point[]){{0, 0}, {1, 1 + 1e-10}, {2, 2}}, UPPER_VERTEX);
    check_triangle("ordinary collinear points", (point[]){{0, 0}, {5, 5}, {10, 10}}, COLLINEAR);
    const double n = 0x1p25;
    /* the two integer products differ by exactly one near the fast-path bound */
    check_triangle("unit determinant on an integer grid", (point[]){{-n, 1 - n}, {0, 0}, {n - 1, n - 2}},
                   NEAR_COLLINEAR_UPPER_VERTEX);
    check_triangle("fractional vertex on an integer grid", (point[]){{-n, -n}, {0, 0x1p-40}, {n, n}}, NEAR_COLLINEAR_UPPER_VERTEX);
    check_triangle("widely separated right angle", (point[]){{-1e15, -1e15}, {0, 0}, {1, -1}}, UPPER_VERTEX);

    /* independent difference scaling preserves tiny nonzero turn components */
    if (hull_orientation(0, 0, DBL_TRUE_MIN, 0, DBL_MAX, DBL_TRUE_MIN) != 1 ||
        hull_orientation(0, 0, DBL_MAX, DBL_TRUE_MIN, DBL_TRUE_MIN, 0) != -1)
        fail("independently scaled differences", 0, "orientation sign");

    /* middle offset is lost in differences; construction still needs its sign */
    const point close[] = {{-DBL_MAX, -DBL_MAX}, {0, DBL_TRUE_MIN}, {DBL_MAX, DBL_MAX}};
    const int signs[] = {-1, 1, 1, -1, -1, 1};
    for (int i = 0; i < 6; i++) {
        point a = close[permutations[i][0]], b = close[permutations[i][1]], c = close[permutations[i][2]];
        if (hull_orientation_strict(a.x, a.y, b.x, b.y, c.x, c.y) != signs[i])
            fail("rounded coordinate differences", i, "strict orientation sign");
    }

    if (failures)
        return 1;
    puts("hull regressions passed");
    return 0;
}
