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

static double check_sum_aggregate(sum_node *node)
{
    if (!node)
        return 0;
    double expected = node->val + check_sum_aggregate(RB_LEFT(node, link)) + check_sum_aggregate(RB_RIGHT(node, link));
    CHECK(node->sum == expected || (isnan(node->sum) && isnan(expected)), "range-sum cached aggregates match the balanced subtree");
    return expected;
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
    hash_tree_tree hashes;
    hash_tree_node first_hash, duplicate_hash;
    hash_tree_init(&hashes);
    CHECK(hash_tree_insert(&hashes, &first_hash, 7, 'a') == 0, "hash inserts a new key");
    CHECK(hash_tree_insert(&hashes, &duplicate_hash, 7, 'b') == 1, "hash reports a duplicate key");
    CHECK(hash_tree_find(&hashes, 7)->val == 'a', "hash duplicate does not mutate the existing value");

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
    test_numeric_boundaries();
    test_rotation_aggregation();
    test_api_validation();
    test_duplicate_and_removal_semantics();
    test_hull_equal_x();
    test_euler_validation_and_destroy();

    if (failures) {
        fprintf(stderr, "%d API regression(s) failed\n", failures);
        return 1;
    }
    puts("API regressions: PASS");
    return 0;
}
