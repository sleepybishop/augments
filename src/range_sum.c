#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "range_sum.h"
#include "sum_accumulator_internal.h"

static int node_cmp(struct sum_node *a, struct sum_node *b)
{
    if (a->key < b->key)
        return -1;
    if (a->key > b->key)
        return 1;
    return 0;
}

static void augment_node(sum_node *node)
{
    if (!node)
        return;

    sum_node *l = RB_LEFT(node, link);
    sum_node *r = RB_RIGHT(node, link);
    node->sum_wide = sum_value(node->val);
    if (l)
        node->sum_wide = sum_combine(node->sum_wide, l->sum_wide);
    if (r)
        node->sum_wide = sum_combine(node->sum_wide, r->sum_wide);
    node->sum = sum_double(node->sum_wide);
}

#undef RB_AUGMENT
#define RB_AUGMENT augment_node
RB_GENERATE_STATIC(sum_tree_rb, sum_node, link, node_cmp)

void sum_tree_init(sum_tree *tree)
{
    if (!tree)
        return;
    RB_INIT(&tree->rbt);
}

static void create_node(sum_node *n, int key, double val)
{
    memset(n, 0, sizeof(*n));
    n->key = key;
    n->val = val;
    n->sum = val;
    n->sum_wide = sum_value(val);
}

int sum_tree_add(sum_tree *tree, sum_node *n, int key, double val)
{
    if (!tree || !n || !isfinite(val))
        return -1;
    sum_node candidate;
    create_node(&candidate, key, val);
    return RB_INSERT_PREPARED(sum_tree_rb, &tree->rbt, n, &candidate) ? 1 : 0;
}

sum_node *sum_tree_find(sum_tree *tree, int key)
{
    if (!tree)
        return NULL;
    sum_node temp = {.key = key};
    return RB_FIND(sum_tree_rb, &tree->rbt, &temp);
}

int sum_tree_remove(sum_tree *tree, int key)
{
    if (!tree)
        return 0;
    sum_node *n = sum_tree_find(tree, key);
    if (!n)
        return 0;
    RB_REMOVE(sum_tree_rb, &tree->rbt, n);
    return 1;
}

void sum_tree_update(sum_tree *tree, int key, double new_val)
{
    if (!tree || !isfinite(new_val))
        return;
    sum_node *n = sum_tree_find(tree, key);
    if (n) {
        n->val = new_val;
        for (sum_node *curr = n; curr != NULL; curr = RB_PARENT(curr, link)) {
            augment_node(curr);
        }
    }
}

double sum_tree_query(sum_tree *tree, int low_key, int high_key)
{
    if (!tree || low_key > high_key)
        return 0.0;

    sum_node *curr = RB_ROOT(&tree->rbt);
    while (curr && (curr->key < low_key || curr->key > high_key)) {
        curr = (curr->key < low_key) ? RB_RIGHT(curr, link) : RB_LEFT(curr, link);
    }
    if (!curr)
        return 0.0;

    sum_accumulator total = sum_value(curr->val);
    for (sum_node *u = RB_LEFT(curr, link); u != NULL;) {
        if (u->key >= low_key) {
            total = sum_combine(total, sum_value(u->val));
            if (RB_RIGHT(u, link))
                total = sum_combine(total, RB_RIGHT(u, link)->sum_wide);
            u = RB_LEFT(u, link);
        } else {
            u = RB_RIGHT(u, link);
        }
    }
    for (sum_node *u = RB_RIGHT(curr, link); u != NULL;) {
        if (u->key <= high_key) {
            total = sum_combine(total, sum_value(u->val));
            if (RB_LEFT(u, link))
                total = sum_combine(total, RB_LEFT(u, link)->sum_wide);
            u = RB_RIGHT(u, link);
        } else {
            u = RB_LEFT(u, link);
        }
    }
    return sum_double(total);
}

void sum_tree_destroy(sum_tree *tree)
{
    if (tree) {
        RB_INIT(&tree->rbt);
    }
}

static void graph_node(sum_node *node, FILE *stream)
{
    fprintf(stream, "  \"node%p\" [fillcolor=\"%s\", label=\"{{ key: %d } | { val: %.2f | sum: %.2f }}\"];\n", (void *)node,
            RB_COLOR(node, link) == RB_BLACK ? "#000000" : "#aa0000", node->key, node->val, node->sum);
    if (RB_LEFT(node, link)) {
        fprintf(stream, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)RB_LEFT(node, link));
    }
    if (RB_RIGHT(node, link)) {
        fprintf(stream, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)RB_RIGHT(node, link));
    }
}

void sum_tree_graph(sum_tree *tree, FILE *stream)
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

        sum_node *node;
        RB_FOREACH(node, sum_tree_rb, &tree->rbt)
        {
            graph_node(node, stream);
        }
        fprintf(stream, "}\n");
    }
}
