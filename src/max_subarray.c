#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "max_subarray.h"

#ifndef INFINITY
#define INFINITY (1.0 / 0.0)
#endif

typedef struct sub_metrics {
    double sum;
    double max_prefix;
    double max_suffix;
    double max_sub;
    int is_empty;
} sub_metrics;

static sub_metrics empty_metrics(void)
{
    sub_metrics m = {.sum = 0.0, .max_prefix = -INFINITY, .max_suffix = -INFINITY, .max_sub = -INFINITY, .is_empty = 1};
    return m;
}

static sub_metrics single_metrics(double val)
{
    sub_metrics m = {.sum = val, .max_prefix = val, .max_suffix = val, .max_sub = val, .is_empty = 0};
    return m;
}

static sub_metrics node_subtree_metrics(const sub_node *n)
{
    if (!n)
        return empty_metrics();
    sub_metrics m = {.sum = n->sum, .max_prefix = n->max_prefix, .max_suffix = n->max_suffix, .max_sub = n->max_sub, .is_empty = 0};
    return m;
}

static sub_metrics combine_metrics(sub_metrics l, sub_metrics r)
{
    if (l.is_empty)
        return r;
    if (r.is_empty)
        return l;

    sub_metrics res;
    res.is_empty = 0;
    res.sum = l.sum + r.sum;
    res.max_prefix = (l.sum + r.max_prefix > l.max_prefix) ? (l.sum + r.max_prefix) : l.max_prefix;
    res.max_suffix = (l.max_suffix + r.sum > r.max_suffix) ? (l.max_suffix + r.sum) : r.max_suffix;

    double max_s = (l.max_sub > r.max_sub) ? l.max_sub : r.max_sub;
    double cross = l.max_suffix + r.max_prefix;
    if (cross > max_s)
        max_s = cross;
    res.max_sub = max_s;
    return res;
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
    sub_metrics tot = combine_metrics(combine_metrics(l, m), r);

    node->sum = tot.sum;
    node->max_prefix = tot.max_prefix;
    node->max_suffix = tot.max_suffix;
    node->max_sub = tot.max_sub;
}

#undef RB_AUGMENT
#define RB_AUGMENT augment_node
RB_GENERATE(_SUB_TREE, sub_node, link, node_cmp)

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
    create_node(n, key, val);
    sub_node *f = RB_INSERT(_SUB_TREE, &tree->rbt, n);
    if (f) {
        return 1; /* duplicate */
    }
    return 0;
}

sub_node *sub_tree_find(sub_tree *tree, int key)
{
    if (!tree)
        return NULL;
    sub_node temp = {.key = key};
    return RB_FIND(_SUB_TREE, &tree->rbt, &temp);
}

int sub_tree_remove(sub_tree *tree, int key)
{
    if (!tree)
        return 0;
    sub_node *n = sub_tree_find(tree, key);
    if (!n)
        return 0;
    RB_REMOVE(_SUB_TREE, &tree->rbt, n);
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

    sub_metrics left_acc = empty_metrics();
    for (sub_node *u = RB_LEFT(curr, link); u != NULL;) {
        if (u->key >= low_key) {
            sub_metrics u_and_right = combine_metrics(single_metrics(u->val), node_subtree_metrics(RB_RIGHT(u, link)));
            left_acc = combine_metrics(u_and_right, left_acc);
            u = RB_LEFT(u, link);
        } else {
            u = RB_RIGHT(u, link);
        }
    }

    sub_metrics right_acc = empty_metrics();
    for (sub_node *u = RB_RIGHT(curr, link); u != NULL;) {
        if (u->key <= high_key) {
            sub_metrics left_and_u = combine_metrics(node_subtree_metrics(RB_LEFT(u, link)), single_metrics(u->val));
            right_acc = combine_metrics(right_acc, left_and_u);
            u = RB_RIGHT(u, link);
        } else {
            u = RB_LEFT(u, link);
        }
    }

    sub_metrics res = combine_metrics(combine_metrics(left_acc, single_metrics(curr->val)), right_acc);
    return res.max_sub;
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
        RB_FOREACH(node, _SUB_TREE, &tree->rbt)
        {
            graph_node(node, stream);
        }
        fprintf(stream, "}\n");
    }
}
