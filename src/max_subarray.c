#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "max_subarray.h"
#include "sum_accumulator_internal.h"

typedef struct sub_metrics {
    double sum, max_prefix, max_suffix, max_sub;
    const sub_wide_metrics *wide;
    int is_empty;
} sub_metrics;

static sub_metrics empty_metrics(void)
{
    return (sub_metrics){.is_empty = 1};
}

static sub_metrics single_metrics(double val)
{
    return (sub_metrics){.sum = val, .max_prefix = val, .max_suffix = val, .max_sub = val};
}

static sub_metrics node_subtree_metrics(const sub_node *n)
{
    if (!n)
        return empty_metrics();
    return (sub_metrics){.sum = n->sum,
                         .max_prefix = n->max_prefix,
                         .max_suffix = n->max_suffix,
                         .max_sub = n->max_sub,
                         .wide = n->metrics_extended ? &n->wide : NULL};
}

static sub_wide_metrics widen_metrics(sub_metrics m)
{
    if (m.wide)
        return *m.wide;
    return (sub_wide_metrics){sum_value(m.sum), sum_value(m.max_prefix), sum_value(m.max_suffix), sum_value(m.max_sub)};
}

static sub_metrics combine_metrics_wide(sub_metrics l, sub_metrics r, sub_wide_metrics *scratch)
{
    sub_wide_metrics lw = widen_metrics(l), rw = widen_metrics(r);
    sub_wide_metrics result;
    result.sum = sum_combine(lw.sum, rw.sum);
    result.max_prefix = sum_max(sum_combine(lw.sum, rw.max_prefix), lw.max_prefix);
    result.max_suffix = sum_max(sum_combine(lw.max_suffix, rw.sum), rw.max_suffix);
    result.max_sub = sum_max(sum_max(lw.max_sub, rw.max_sub), sum_combine(lw.max_suffix, rw.max_prefix));
    *scratch = result;
    sub_metrics res = {.sum = sum_double(result.sum),
                       .max_prefix = sum_double(result.max_prefix),
                       .max_suffix = sum_double(result.max_suffix),
                       .max_sub = sum_double(result.max_sub)};
    if (result.sum.exponent || result.max_prefix.exponent || result.max_suffix.exponent || result.max_sub.exponent)
        res.wide = scratch;
    return res;
}

static inline sub_metrics combine_metrics(sub_metrics l, sub_metrics r, sub_wide_metrics *scratch)
{
    if (l.is_empty || r.is_empty) {
        sub_metrics res = l.is_empty ? r : l;
        if (res.wide) {
            *scratch = *res.wide;
            res.wide = scratch;
        }
        return res;
    }

    if (!l.wide && !r.wide) {
        double total = l.sum + r.sum;
        double prefix = l.sum + r.max_prefix;
        double suffix = l.max_suffix + r.sum;
        double cross = l.max_suffix + r.max_prefix;
        /* strict endpoints also reject directed overflow saturated at DBL_MAX;
         * all other native results have exact original rounding */
        if (fabs(total) < DBL_MAX && fabs(prefix) < DBL_MAX && fabs(suffix) < DBL_MAX && fabs(cross) < DBL_MAX) {
            double max_sub = l.max_sub > r.max_sub ? l.max_sub : r.max_sub;
            return (sub_metrics){.sum = total,
                                 .max_prefix = prefix > l.max_prefix ? prefix : l.max_prefix,
                                 .max_suffix = suffix > r.max_suffix ? suffix : r.max_suffix,
                                 .max_sub = cross > max_sub ? cross : max_sub};
        }
    }
    return combine_metrics_wide(l, r, scratch);
}

static int node_cmp(struct sub_node *a, struct sub_node *b)
{
    if (a->key < b->key)
        return -1;
    if (a->key > b->key)
        return 1;
    return 0;
}

static void augment_node(sub_node *node)
{
    if (!node)
        return;

    sub_metrics l = node_subtree_metrics(RB_LEFT(node, link));
    sub_metrics m = single_metrics(node->val);
    sub_metrics r = node_subtree_metrics(RB_RIGHT(node, link));
    sub_wide_metrics scratch, result;
    sub_metrics tot = combine_metrics(combine_metrics(l, m, &scratch), r, &result);

    if (tot.wide)
        node->wide = *tot.wide;
    node->metrics_extended = tot.wide != NULL;
    node->sum = tot.sum;
    node->max_prefix = tot.max_prefix;
    node->max_suffix = tot.max_suffix;
    node->max_sub = tot.max_sub;
}

#undef RB_AUGMENT
#define RB_AUGMENT augment_node
RB_GENERATE_STATIC(sub_tree_rb, sub_node, link, node_cmp)

void sub_tree_init(sub_tree *tree)
{
    if (!tree)
        return;
    RB_INIT(&tree->rbt);
}

static void create_node(sub_node *n, int key, double val)
{
    memset(n, 0, sizeof(*n));
    n->key = key;
    n->val = val;
    n->sum = val;
    n->max_prefix = val;
    n->max_suffix = val;
    n->max_sub = val;
}

int sub_tree_add(sub_tree *tree, sub_node *n, int key, double val)
{
    if (!tree || !n || !isfinite(val))
        return -1;
    sub_node candidate;
    create_node(&candidate, key, val);
    return RB_INSERT_PREPARED(sub_tree_rb, &tree->rbt, n, &candidate) ? 1 : 0;
}

sub_node *sub_tree_find(sub_tree *tree, int key)
{
    if (!tree)
        return NULL;
    sub_node temp = {.key = key};
    return RB_FIND(sub_tree_rb, &tree->rbt, &temp);
}

int sub_tree_remove(sub_tree *tree, int key)
{
    if (!tree)
        return 0;
    sub_node *n = sub_tree_find(tree, key);
    if (!n)
        return 0;
    RB_REMOVE(sub_tree_rb, &tree->rbt, n);
    return 1;
}

void sub_tree_update(sub_tree *tree, int key, double new_val)
{
    if (!tree || !isfinite(new_val))
        return;
    sub_node *n = sub_tree_find(tree, key);
    if (n) {
        n->val = new_val;
        for (sub_node *curr = n; curr != NULL; curr = RB_PARENT(curr, link)) {
            augment_node(curr);
        }
    }
}

double sub_tree_query(sub_tree *tree, int low_key, int high_key)
{
    if (!tree || low_key > high_key)
        return -INFINITY;

    sub_node *curr = RB_ROOT(&tree->rbt);
    while (curr && (curr->key < low_key || curr->key > high_key)) {
        curr = (curr->key < low_key) ? RB_RIGHT(curr, link) : RB_LEFT(curr, link);
    }
    if (!curr)
        return -INFINITY;

    sub_wide_metrics left_wide, right_wide, branch_wide, result_wide;
    sub_metrics left_acc = empty_metrics();
    for (sub_node *u = RB_LEFT(curr, link); u != NULL;) {
        if (u->key >= low_key) {
            sub_metrics u_and_right =
                combine_metrics(single_metrics(u->val), node_subtree_metrics(RB_RIGHT(u, link)), &branch_wide);
            left_acc = combine_metrics(u_and_right, left_acc, &left_wide);
            u = RB_LEFT(u, link);
        } else {
            u = RB_RIGHT(u, link);
        }
    }

    sub_metrics right_acc = empty_metrics();
    for (sub_node *u = RB_RIGHT(curr, link); u != NULL;) {
        if (u->key <= high_key) {
            sub_metrics left_and_u = combine_metrics(node_subtree_metrics(RB_LEFT(u, link)), single_metrics(u->val), &branch_wide);
            right_acc = combine_metrics(right_acc, left_and_u, &right_wide);
            u = RB_RIGHT(u, link);
        } else {
            u = RB_LEFT(u, link);
        }
    }

    sub_metrics res = combine_metrics(combine_metrics(left_acc, single_metrics(curr->val), &branch_wide), right_acc, &result_wide);
    return res.is_empty ? -INFINITY : res.max_sub;
}

void sub_tree_destroy(sub_tree *tree)
{
    if (tree) {
        RB_INIT(&tree->rbt);
    }
}

static void graph_node(sub_node *node, FILE *stream)
{
    fprintf(stream,
            "  \"node%p\" [fillcolor=\"%s\", label=\"{{ key: %d } | { val: %.2f | sum: %.2f } | { pref: %.2f | suff: %.2f | "
            "max_sub: %.2f }}\"];\n",
            (void *)node, RB_COLOR(node, link) == RB_BLACK ? "#000000" : "#aa0000", node->key, node->val, node->sum,
            node->max_prefix, node->max_suffix, node->max_sub);
    if (RB_LEFT(node, link)) {
        fprintf(stream, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)RB_LEFT(node, link));
    }
    if (RB_RIGHT(node, link)) {
        fprintf(stream, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)RB_RIGHT(node, link));
    }
}

void sub_tree_graph(sub_tree *tree, FILE *stream)
{
    if (!stream)
        stream = stdout;
    if (tree) {
        fprintf(stream, "digraph {\n");
        fprintf(stream,
                "graph [ranksep=\"0.25\", rankdir=\"TB\", fontname=\"Monofur\", bgcolor=\"transparent\", nodesep=\"0.125\"];\n");
        fprintf(stream, "node [fontname=\"Monofur\", color=\"#cccccc\", style=\"filled\", height=\"0\", width=\"1\", "
                        "shape=\"Mrecord\", fontcolor=\"#ffffff\"];\n");
        fprintf(stream,
                "edge [fontname=\"Monofur\", color=\"#cccccc\", arrowsize=\"0.80\", penwidth=\"2.0\", fontcolor=\"#cccccc\"];\n");

        sub_node *node;
        RB_FOREACH(node, sub_tree_rb, &tree->rbt)
        {
            graph_node(node, stream);
        }
        fprintf(stream, "}\n");
    }
}
