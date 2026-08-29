#include <limits.h>
#include <math.h>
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
    CHECK(os_tree_add(&order, NULL, 1) == -1, "order-statistic insert rejects null node");
    CHECK(sum_tree_add(&sums, NULL, 1, 1.0) == -1, "range-sum insert rejects null node");
    CHECK(min_tree_add(&mins, NULL, 1, 1.0) == -1, "range-min insert rejects null node");
    CHECK(ps_tree_add(&priorities, NULL, 1.0, 1.0) == -1, "priority insert rejects null node");
    CHECK(sub_tree_add(&subarrays, NULL, 1, 1.0) == -1, "max-subarray insert rejects null node");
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
