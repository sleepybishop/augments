#include <fenv.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "src/dynamic_hull.h"
#include "src/euler_tour.h"
#include "src/hash_tree.h"
#include "src/incremental_hull.h"
#include "src/interval_tree.h"
#include "src/lcp_tree.h"
#include "src/max_subarray.h"
#include "src/order_statistic.h"
#include "src/priority_search.h"
#include "src/range_min.h"
#include "src/range_sum.h"
#include "src/rope.h"

static int failures;

#define CHECK(condition, message)                                                                                                  \
    do {                                                                                                                           \
        if (!(condition)) {                                                                                                        \
            fprintf(stderr, "FAIL: %s\n", message);                                                                                \
            failures++;                                                                                                            \
        }                                                                                                                          \
    } while (0)

static int close_enough(double actual, double expected)
{
    return fabs(actual - expected) < 1e-12;
}

typedef struct color_node {
    int key, black_count;
    RB_ENTRY(color_node) link;
} color_node;
RB_HEAD(color_tree, color_node);

/* generated insertion helper must allow this caller-supplied comparator name */
static int candidate(color_node *a, color_node *b)
{
    return (a->key > b->key) - (a->key < b->key);
}

static void color_augment(color_node *node)
{
    color_node *left = RB_LEFT(node, link), *right = RB_RIGHT(node, link);
    node->black_count = (RB_COLOR(node, link) == RB_BLACK) + (left ? left->black_count : 0) + (right ? right->black_count : 0);
}

#undef RB_AUGMENT
#define RB_AUGMENT(node) color_augment(node)
RB_GENERATE_STATIC(color_tree, color_node, link, candidate)

static int check_black_count(color_node *node)
{
    if (!node)
        return 0;
    int count = RB_COLOR(node, link) == RB_BLACK;
    count += check_black_count(RB_LEFT(node, link)) + check_black_count(RB_RIGHT(node, link));
    CHECK(node->black_count == count, "color-dependent cache matches the number of black nodes in the subtree");
    return count;
}

static void test_color_aggregation(void)
{
    const int keys[] = {10, 5, 15, 3, 7, 12, 17, 1, 2, 4, 6, 8, 9, 11, 13, 14, 16, 18, 19, 20};
    color_node nodes[sizeof(keys) / sizeof(keys[0])];
    for (int sign = 1; sign >= -1; sign -= 2) {
        struct color_tree tree = RB_INITIALIZER(&tree);
        for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
            nodes[i].key = sign * keys[i];
            RB_INSERT(color_tree, &tree, &nodes[i]);
            check_black_count(RB_ROOT(&tree));
        }
        for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
            RB_REMOVE(color_tree, &tree, &nodes[i]);
            check_black_count(RB_ROOT(&tree));
        }
    }
}

/* fixture uses only 0 and +/-1e308; count units for exact oracle cancellation */
static int check_sum_aggregate(sum_node *node)
{
    if (!node)
        return 0;
    int units = (node->val > 0) - (node->val < 0);
    units += check_sum_aggregate(RB_LEFT(node, link)) + check_sum_aggregate(RB_RIGHT(node, link));
    double expected = units > 1 ? INFINITY : units < -1 ? -INFINITY : units * 1e308;
    CHECK(node->sum == expected, "range-sum cached aggregates match the balanced subtree");
    return units;
}

static void check_sum_noop_updates(sum_tree *tree, int low, int high)
{
    check_sum_aggregate(RB_ROOT(&tree->rbt));
    double before[13][13];
    for (int i = low; i <= high; i++)
        for (int j = i; j <= high; j++)
            before[i - low][j - low] = sum_tree_query(tree, i, j);

    for (int key = low; key <= high; key++) {
        sum_node *node = sum_tree_find(tree, key);
        if (node)
            sum_tree_update(tree, key, node->val);
    }

    for (int i = low; i <= high; i++) {
        for (int j = i; j <= high; j++) {
            double old_sum = before[i - low][j - low];
            double new_sum = sum_tree_query(tree, i, j);
            CHECK(old_sum == new_sum || (isnan(old_sum) && isnan(new_sum)),
                  "range-sum queries do not change after updates that preserve every value");
        }
    }
}

static void test_rotation_aggregation(void)
{
    const int keys[] = {10, 11, 12, 9, 1, 0, 4, 2, 3, 8, 7, 6, 5};
    const double values[] = {0, 0, 0, 0, 0, 0, 1e308, 0, 0, 0, 0, -1e308, -1e308};
    const int removals[] = {0, 1, 12, 11, 2, 10, 3, 9, 4, 8, 5, 7, 6};

    /* mirroring the keys exercises both rotation directions */
    for (int direction = 1; direction >= -1; direction -= 2) {
        sum_tree sums;
        sum_node nodes[13];
        sum_tree_init(&sums);
        for (int i = 0; i < 13; i++)
            CHECK(sum_tree_add(&sums, &nodes[i], direction * keys[i], values[i]) == 0,
                  "range-sum inserts a rotation regression key");

        if (direction == 1) {
            CHECK(sum_tree_query(&sums, 0, 9) == -1e308, "range-sum rotations refresh overflowed ancestor aggregates");
            sum_tree_update(&sums, 7, 0);
            CHECK(sum_tree_query(&sums, 0, 9) == -1e308, "range-sum result is unchanged by a no-op update");
        }

        int low = direction == 1 ? 0 : -12;
        int high = direction == 1 ? 12 : 0;
        check_sum_noop_updates(&sums, low, high);
        for (int i = 0; i < 13; i++) {
            CHECK(sum_tree_remove(&sums, direction * removals[i]) == 1, "range-sum removes a rotation regression key");
            check_sum_noop_updates(&sums, low, high);
        }
    }
}

static void test_sum_rounding(void)
{
    double half_ulp = DBL_EPSILON / 2;
    double overflow_half_ulp = (DBL_MAX - nextafter(DBL_MAX, 0.0)) / 2;
    const struct {
        double a, b, expected;
    } cases[] = {
        {1.0, nextafter(half_ulp, INFINITY), nextafter(1.0, INFINITY)},
        {1.0, half_ulp, 1.0},
        {DBL_MAX, nextafter(overflow_half_ulp, 0.0), DBL_MAX},
        {DBL_MAX, overflow_half_ulp, INFINITY},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        for (int sign = 1; sign >= -1; sign -= 2) {
            sum_tree tree;
            sum_node nodes[2];
            sum_tree_init(&tree);
            sum_tree_add(&tree, &nodes[0], 0, sign * cases[i].a);
            sum_tree_add(&tree, &nodes[1], 1, sign * cases[i].b);
            double expected = sign * cases[i].expected;
            CHECK(RB_ROOT(&tree.rbt)->sum == expected, "cached two-value sum rounds once to double");
            CHECK(sum_tree_query(&tree, 0, 1) == expected, "two-value range query rounds once to double");
        }
    }
}

static void test_sum_directed_rounding(void)
{
    fenv_t saved;
    if (fegetenv(&saved) != 0) {
        CHECK(0, "save the floating-point environment");
        return;
    }
    const int modes[] = {
        fegetround(),
#ifdef FE_DOWNWARD
        FE_DOWNWARD,
#endif
#ifdef FE_UPWARD
        FE_UPWARD,
#endif
#ifdef FE_TOWARDZERO
        FE_TOWARDZERO,
#endif
    };
    const int units[] = {0, 1, -1, 1, 0};
    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
        if (fesetround(modes[i]) != 0)
            continue;
        for (int sign = 1; sign >= -1; sign -= 2) {
            sum_tree tree;
            sum_node nodes[5];
            sum_tree_init(&tree);
            for (int k = 0; k < 5; k++)
                sum_tree_add(&tree, &nodes[k], k, units[k] * sign * DBL_MAX);
            CHECK(sum_tree_query(&tree, 0, 4) == sign * DBL_MAX, "range-sum cancels overflow in the active rounding mode");

            /* after overflow, the subnormal still determines directed rounding */
            const double unit = ldexp(1.0, DBL_MAX_EXP - 2);
            const double values[] = {2 * unit, 2 * unit, -DBL_TRUE_MIN, -unit};
            sum_tree_init(&tree);
            for (int k = 0; k < 4; k++)
                sum_tree_add(&tree, &nodes[k], k, sign * values[k]);
            volatile double boundary = sign * 3 * unit;
            double expected = boundary - sign * DBL_TRUE_MIN;
            CHECK(sum_tree_query(&tree, 0, 3) == expected, "scaled range-sum retains the direction of a subnormal addend");
        }
    }
    CHECK(fesetenv(&saved) == 0, "restore the floating-point environment");
}

static void test_subarray_overflow(void)
{
    const double unit = ldexp(1.0, DBL_MAX_EXP - 2);
    const int units[] = {-2, -2, 3};
    sub_tree tree;
    sub_node nodes[7];
    sub_tree_init(&tree);
    for (int i = 0; i < 3; i++)
        sub_tree_add(&tree, &nodes[i], i, units[i] * unit);
    sub_node *root = RB_ROOT(&tree.rbt);
    CHECK(root->sum == -unit && root->max_prefix == -unit, "max-subarray preserves finite sum and prefix after negative overflow");
    CHECK(root->max_suffix == 3 * unit && sub_tree_query(&tree, 0, 2) == 3 * unit, "max-subarray retains the best final element");

    for (int i = 0; i < 3; i++)
        sub_tree_update(&tree, i, -units[i] * unit);
    CHECK(root->sum == unit && root->max_suffix == unit, "max-subarray recovers the finite suffix after positive overflow");
    CHECK(root->max_prefix == INFINITY && sub_tree_query(&tree, 0, 2) == INFINITY, "max-subarray projects a true overflow");

    /* the two child subtree totals are -6 and +6 units; neither fits in double */
    const int keys[] = {3, 1, 5, 0, 2, 4, 6};
    const int child_units[] = {-2, -2, -2, 0, 3, 3, 0};
    sub_tree_init(&tree);
    for (int i = 0; i < 7; i++) {
        int k = keys[i];
        sub_tree_add(&tree, &nodes[k], k, child_units[k] * unit);
    }
    root = RB_ROOT(&tree.rbt);
    CHECK(root->sum == 0 && root->max_prefix == 0, "max-subarray cancels overflow across cached child subtrees");
    CHECK(root->max_suffix == INFINITY && root->max_sub == INFINITY, "max-subarray retains overflowing child maxima");
}

static void test_numeric_boundaries(void)
{
    sum_tree sums;
    sum_node sum_nodes[31];
    sum_tree_init(&sums);
    for (int i = 0; i < 31; i++)
        CHECK(sum_tree_add(&sums, &sum_nodes[i], i + 1, 1.0) == 0, "range-sum insertion succeeds");
    sum_tree_update(&sums, 5, 1.0000005);
    CHECK(close_enough(sum_tree_query(&sums, 1, 31), 31.0000005), "range-sum propagates sub-micro updates");
    CHECK(close_enough(sum_tree_query(&sums, INT_MIN, INT_MAX), 31.0000005), "range-sum handles INT_MIN");
    CHECK(close_enough(sum_tree_query(&sums, 2, 1), 0.0), "range-sum handles reversed ranges");

    /* out-of-range large values must not cause catastrophic cancellation */
    sum_tree cancel_sums;
    sum_node cancel_nodes[2];
    sum_tree_init(&cancel_sums);
    CHECK(sum_tree_add(&cancel_sums, &cancel_nodes[0], 1, 1e16) == 0, "range-sum inserts large prefix key");
    CHECK(sum_tree_add(&cancel_sums, &cancel_nodes[1], 2, 1.0) == 0, "range-sum inserts small target key");
    CHECK(sum_tree_query(&cancel_sums, 2, 2) == 1.0, "range-sum avoids catastrophic cancellation from out-of-range keys");

    sum_tree wide;
    sum_tree_init(&wide);
    const int units[] = {0, 1, -1, 1, 0, -1, -1, -1, 1, 1, 1};
    const int count = sizeof(units) / sizeof(units[0]);
    sum_node wide_nodes[sizeof(units) / sizeof(units[0])];
    for (int i = 0; i < 5; i++)
        sum_tree_add(&wide, &wide_nodes[i], i, units[i] * DBL_MAX);
    CHECK(sum_tree_query(&wide, 0, 4) == DBL_MAX, "range-sum cancels intermediate overflow in the query");
    sum_tree_destroy(&wide);

    /* powers of two give exact significands even when subtree totals exceed DBL_MAX */
    const double unit = ldexp(1.0, DBL_MAX_EXP - 1);
    for (int i = 0; i < count; i++)
        CHECK(sum_tree_add(&wide, &wide_nodes[i], i, units[i] * unit) == 0, "range-sum inserts extreme values");
    for (int low = 0; low < count; low++) {
        int balance = 0;
        for (int high = low; high < count; high++) {
            balance += units[high];
            double expected = balance > 1 ? INFINITY : balance < -1 ? -INFINITY : balance * unit;
            CHECK(sum_tree_query(&wide, low, high) == expected, "range-sum preserves cancellation across extreme subtrees");
        }
    }

    min_tree mins;
    min_node min_nodes[31];
    min_tree_init(&mins);
    for (int i = 0; i < 31; i++)
        CHECK(min_tree_add(&mins, &min_nodes[i], i + 1, i == 4 ? 1.0 : 10.0) == 0, "range-min insertion succeeds");
    min_tree_update(&mins, 5, 1.0000005);
    CHECK(close_enough(min_tree_query(&mins, 1, 31), 1.0000005), "range-min propagates sub-micro updates");
    CHECK(isinf(min_tree_query(&mins, 2, 1)), "range-min handles reversed ranges");

    sub_tree subarrays;
    sub_node sub_nodes[31];
    sub_tree_init(&subarrays);
    for (int i = 0; i < 31; i++)
        CHECK(sub_tree_add(&subarrays, &sub_nodes[i], i + 1, 1.0) == 0, "max-subarray insertion succeeds");
    sub_tree_update(&subarrays, 5, 1.0000005);
    CHECK(close_enough(sub_tree_query(&subarrays, 1, 31), 31.0000005), "max-subarray propagates sub-micro updates");
    CHECK(isinf(sub_tree_query(&subarrays, 2, 1)), "max-subarray handles reversed ranges");
}

static void test_api_validation(void)
{
    itree intervals;
    os_tree order;
    sum_tree sums;
    min_tree mins;
    ps_tree priorities;
    sub_tree subarrays;
    hash_tree_tree hashes;
    lcp_tree prefixes;
    rope text;

    interval_tree_init(&intervals);
    os_tree_init(&order);
    sum_tree_init(&sums);
    min_tree_init(&mins);
    ps_tree_init(&priorities);
    sub_tree_init(&subarrays);
    hash_tree_init(&hashes);
    lcp_tree_init(&prefixes);
    rope_init(&text);

    CHECK(interval_tree_add(&intervals, NULL, 1, 2, 3) == -1, "interval insert rejects null node");
    itree_node reserved_node;
    CHECK(interval_tree_add(&intervals, &reserved_node, 1, 2, SIZE_MAX) == -1, "interval insert rejects reserved SIZE_MAX id");
    CHECK(os_tree_add(&order, NULL, 1) == -1, "order-statistic insert rejects null node");
    CHECK(sum_tree_add(&sums, NULL, 1, 1.0) == -1, "range-sum insert rejects null node");
    sum_node bad_sum_node;
    CHECK(sum_tree_add(&sums, &bad_sum_node, 1, NAN) == -1, "range-sum insert rejects NaN");
    CHECK(min_tree_add(&mins, NULL, 1, 1.0) == -1, "range-min insert rejects null node");
    min_node bad_min_node;
    CHECK(min_tree_add(&mins, &bad_min_node, 1, NAN) == -1, "range-min insert rejects NaN");
    CHECK(ps_tree_add(&priorities, NULL, 1.0, 1.0) == -1, "priority insert rejects null node");
    CHECK(sub_tree_add(&subarrays, NULL, 1, 1.0) == -1, "max-subarray insert rejects null node");
    sub_node bad_sub_node;
    CHECK(sub_tree_add(&subarrays, &bad_sub_node, 1, NAN) == -1, "max-subarray insert rejects NaN");
    CHECK(hash_tree_insert(&hashes, NULL, 1, 'a') == -1, "hash insert rejects null node");
    CHECK(lcp_tree_add(&prefixes, NULL, "a") == -1, "LCP insert rejects null node");
    CHECK(rope_insert(&text, NULL, 0, 'a') == -1, "rope insert rejects null node");

    rope_node rope_node_value;
    CHECK(rope_insert(&text, &rope_node_value, 1, 'a') == -1, "rope rejects an out-of-bounds insertion");
}

static void test_duplicate_and_removal_semantics(void)
{
    os_tree order;
    os_node order_nodes[2];
    os_tree_init(&order);
    os_tree_add(&order, &order_nodes[0], 0);
    os_tree_add(&order, &order_nodes[1], 1);
    CHECK(os_tree_add(&order, &order_nodes[0], 0) == 1, "order-statistic reports a duplicate node");
    CHECK(os_tree_select(&order, 1) == &order_nodes[1], "retrying a linked node preserves its child and subtree size");

    hash_tree_tree hashes;
    hash_tree_node first_hash, duplicate_hash;
    hash_tree_init(&hashes);
    CHECK(hash_tree_insert(&hashes, &first_hash, 7, 'a') == 0, "hash inserts a new key");
    CHECK(hash_tree_insert(&hashes, &duplicate_hash, 7, 'b') == 1, "hash reports a duplicate key");
    CHECK(hash_tree_find(&hashes, 7)->val == 'a', "hash duplicate does not mutate the existing value");
    hash_tree_insert(&hashes, &duplicate_hash, 8, 'c');
    uint64_t hash = hash_tree_hash(&hashes);
    CHECK(hash_tree_insert(&hashes, &first_hash, 7, 'b') == 1, "hash reports a duplicate linked node");
    CHECK(first_hash.val == 'a' && hash_tree_hash(&hashes) == hash, "retrying a linked hash node preserves its data and hash");

    itree intervals;
    itree_node nodes[3];
    interval_tree_init(&intervals);
    for (size_t i = 0; i < 3; i++)
        CHECK(interval_tree_add(&intervals, &nodes[i], 10, 20, i + 1) == 0, "interval inserts duplicate bounds");
    CHECK(interval_tree_remove(&intervals, 10, 20, 2) == 1, "interval removes one exact id");
    CHECK(interval_tree_remove(&intervals, 10, 20, (size_t)-1) == 2, "interval wildcard removes remaining bounds");
}

static void test_hull_equal_x(void)
{
    inc_hull_tree incremental;
    inc_hull_node inc_nodes[3];
    inc_hull_init(&incremental);
    inc_hull_insert(&incremental, &inc_nodes[0], 0.0, 0.0);
    inc_hull_insert(&incremental, &inc_nodes[1], 0.0, 1.0);
    inc_hull_insert(&incremental, &inc_nodes[2], 1.0, 0.0);

    size_t count = 0;
    inc_hull_node *point;
    RB_FOREACH(point, inc_hull_rb, &incremental.rbt)
    {
        if (point->x == 0.0)
            CHECK(point->y == 1.0, "incremental hull keeps the highest equal-x point");
        count++;
    }
    CHECK(count == 2, "incremental hull keeps one point per x-coordinate");

    dyn_hull_tree dynamic;
    dyn_hull_node dyn_nodes[3];
    dyn_hull_init(&dynamic);
    dyn_hull_insert(&dynamic, &dyn_nodes[0], 0.0, 0.0);
    dyn_hull_insert(&dynamic, &dyn_nodes[1], 0.0, 1.0);
    dyn_hull_insert(&dynamic, &dyn_nodes[2], 1.0, 0.0);

    FILE *output = tmpfile();
    CHECK(output != NULL, "temporary hull output opens");
    if (output) {
        char line[64];
        dyn_hull_query(&dynamic, output);
        rewind(output);
        CHECK(fgets(line, sizeof(line), output) && strcmp(line, "0.0 1.0\n") == 0, "dynamic hull keeps the highest equal-x point");
        CHECK(fgets(line, sizeof(line), output) && strcmp(line, "1.0 0.0\n") == 0, "dynamic hull retains the next x-coordinate");
        CHECK(fgets(line, sizeof(line), output) == NULL, "dynamic hull emits no dominated equal-x point");
        fclose(output);
    }

    /* collinear interior points must be excluded regardless of insertion order */
    dyn_hull_tree collinear_hull;
    dyn_hull_node collinear_nodes[3];
    dyn_hull_init(&collinear_hull);
    dyn_hull_insert(&collinear_hull, &collinear_nodes[0], 0.0, 0.0);
    dyn_hull_insert(&collinear_hull, &collinear_nodes[1], 5.0, 5.0);
    dyn_hull_insert(&collinear_hull, &collinear_nodes[2], 10.0, 10.0);

    output = tmpfile();
    CHECK(output != NULL, "temporary collinear hull output opens");
    if (output) {
        char line[64];
        dyn_hull_query(&collinear_hull, output);
        rewind(output);
        CHECK(fgets(line, sizeof(line), output) && strcmp(line, "0.0 0.0\n") == 0, "collinear hull keeps left endpoint");
        CHECK(fgets(line, sizeof(line), output) && strcmp(line, "10.0 10.0\n") == 0, "collinear hull skips interior midpoint");
        CHECK(fgets(line, sizeof(line), output) == NULL, "collinear hull emits only extreme endpoints");
        fclose(output);
    }
}

static void count_ps_cb(ps_node *node, void *arg)
{
    (void)node;
    (*(size_t *)arg)++;
}

static void count_dyn_hull_cb(dyn_hull_node *node, void *arg)
{
    (void)node;
    (*(size_t *)arg)++;
}

static void test_ps_infinite_bounds_and_hull_api(void)
{
    ps_tree priorities;
    ps_node ps_nodes[3];
    ps_tree_init(&priorities);
    CHECK(ps_tree_add(&priorities, &ps_nodes[0], -10.0, -5.0) == 0, "priority search inserts negative point");
    CHECK(ps_tree_add(&priorities, &ps_nodes[1], 0.0, 2.0) == 0, "priority search inserts middle point");
    CHECK(ps_tree_add(&priorities, &ps_nodes[2], 10.0, 8.0) == 0, "priority search inserts positive point");

    size_t seen = 0;
    ps_tree_query(&priorities, -INFINITY, INFINITY, -INFINITY, count_ps_cb, &seen);
    CHECK(seen == 3, "priority search supports infinite bounds");
    seen = 0;
    ps_tree_query(&priorities, -INFINITY, 0.0, 0.0, count_ps_cb, &seen);
    CHECK(seen == 1, "priority search supports half-infinite x bound");
    seen = 0;
    ps_tree_query(&priorities, NAN, INFINITY, -INFINITY, count_ps_cb, &seen);
    CHECK(seen == 0, "priority search rejects NaN bounds");

    inc_hull_tree inc;
    inc_hull_node inc_nodes[4];
    inc_hull_init(&inc);
    CHECK(inc_hull_insert(&inc, &inc_nodes[0], 0.0, 0.0) == 0, "incremental hull inserts left endpoint");
    CHECK(inc_hull_insert(&inc, &inc_nodes[1], 10.0, 0.0) == 0, "incremental hull inserts right endpoint");
    CHECK(inc_hull_insert(&inc, &inc_nodes[2], 5.0, 5.0) == 0, "incremental hull inserts apex");
    inc_nodes[3].x = 42.0;
    inc_nodes[3].y = 42.0;
    CHECK(inc_hull_insert(&inc, &inc_nodes[3], 5.0, 2.0) == 1, "incremental hull reports dominated equal-x point");
    CHECK(inc_nodes[3].x == 42.0 && inc_nodes[3].y == 42.0, "incremental hull does not mutate rejected equal-x node");
    CHECK(inc_hull_insert(&inc, &inc_nodes[3], 5.0, NAN) == -1, "incremental hull rejects NaN");

    dyn_hull_tree dyn;
    dyn_hull_node dyn_nodes[4];
    dyn_hull_init(&dyn);
    CHECK(dyn_hull_insert(&dyn, &dyn_nodes[0], 0.0, 0.0) == 0, "dynamic hull inserts left endpoint");
    CHECK(dyn_hull_insert(&dyn, &dyn_nodes[1], 10.0, 0.0) == 0, "dynamic hull inserts right endpoint");
    CHECK(dyn_hull_insert(&dyn, &dyn_nodes[2], 5.0, 5.0) == 0, "dynamic hull inserts apex");
    CHECK(dyn_hull_insert(&dyn, &dyn_nodes[3], 5.0, 2.0) == 1, "dynamic hull reports dominated equal-x point");
    CHECK(dyn_hull_insert(&dyn, &dyn_nodes[3], 5.0, NAN) == -1, "dynamic hull rejects NaN");

    size_t hull_count = 0;
    dyn_hull_foreach(&dyn, count_dyn_hull_cb, &hull_count);
    CHECK(hull_count == 3, "dynamic hull foreach visits all hull vertices");

    lcp_tree graph_lcp;
    lcp_node graph_nodes[2];
    lcp_tree_init(&graph_lcp);
    CHECK(lcp_tree_add(&graph_lcp, &graph_nodes[0], "\x01") == 0, "LCP inserts control-byte string");
    CHECK(lcp_tree_add(&graph_lcp, &graph_nodes[1], "\\x01") == 0, "LCP inserts literal backslash-x01 string");
    FILE *dot = tmpfile();
    CHECK(dot != NULL, "temporary LCP graph output opens");
    if (dot) {
        char buf[1024];
        lcp_tree_graph(&graph_lcp, dot);
        rewind(dot);
        size_t n = fread(buf, 1, sizeof(buf) - 1, dot);
        buf[n] = '\0';
        CHECK(strstr(buf, "str: '\\\\x01'") != NULL, "LCP graph escapes control byte");
        CHECK(strstr(buf, "str: '\\\\x5cx01'") != NULL, "LCP graph keeps literal backslash-x01 distinct");
        fclose(dot);
    }
}

static void test_euler_validation_and_destroy(void)
{
    euler_tour tour;
    ett_node vertices[2], directed_edges[2];
    ett_node *vertex_ptrs[2] = {&vertices[0], &vertices[1]};
    edge_map_node edge_maps[2];
    euler_tour_init(&tour, 2, vertex_ptrs);

    euler_tour_link(&tour, -1, 1, &directed_edges[0], &directed_edges[1], &edge_maps[0], &edge_maps[1]);
    CHECK(!euler_tour_connected(&tour, -1, 1), "Euler tour rejects negative vertices");
    euler_tour_link(&tour, 0, 2, &directed_edges[0], &directed_edges[1], &edge_maps[0], &edge_maps[1]);
    CHECK(!euler_tour_connected(&tour, 0, 2), "Euler tour rejects out-of-range vertices");

    euler_tour_link(&tour, 0, 1, &directed_edges[0], &directed_edges[1], &edge_maps[0], &edge_maps[1]);
    CHECK(euler_tour_connected(&tour, 0, 1), "Euler tour links valid vertices");
    euler_tour_destroy(&tour);
    CHECK(!euler_tour_connected(&tour, 0, 1), "Euler tour destroy resets connectivity");
}

int main(void)
{
    test_color_aggregation();
    test_sum_rounding();
    test_sum_directed_rounding();
    test_subarray_overflow();
    test_numeric_boundaries();
    test_rotation_aggregation();
    test_api_validation();
    test_duplicate_and_removal_semantics();
    test_hull_equal_x();
    test_ps_infinite_bounds_and_hull_api();
    test_euler_validation_and_destroy();

    if (failures) {
        fprintf(stderr, "%d API regression(s) failed\n", failures);
        return 1;
    }
    puts("API regressions: PASS");
    return 0;
}
