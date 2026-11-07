#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "range_min.h"

#ifndef INFINITY
#define INFINITY (1.0 / 0.0)
#endif

static int node_cmp(struct min_node *a, struct min_node *b)
{
    if (a->key < b->key)
        return -1;
    if (a->key > b->key)
        return 1;
    return 0;
}

static void augment_node(min_node *node)
{
    if (!node)
        return;

    min_node *l = RB_LEFT(node, link);
    min_node *r = RB_RIGHT(node, link);

    node->min_val = node->val;
    if (l && l->min_val < node->min_val)
        node->min_val = l->min_val;
    if (r && r->min_val < node->min_val)
        node->min_val = r->min_val;
}

#undef RB_AUGMENT
#define RB_AUGMENT augment_node
RB_GENERATE(_MIN_TREE, min_node, link, node_cmp)

void min_tree_init(min_tree *tree)
{
    if (!tree)
        return;
    RB_INIT(&tree->rbt);
}

static void create_node(min_node *n, int key, double val)
{
    memset(n, 0, sizeof(*n));
    n->key = key;
    n->val = val;
    n->min_val = val;
}

int min_tree_add(min_tree *tree, min_node *n, int key, double val)
{
    if (!tree || !n || !isfinite(val))
        return -1;
    create_node(n, key, val);
    min_node *f = RB_INSERT(_MIN_TREE, &tree->rbt, n);
    if (f) {
        return 1; /* duplicate */
    }
    return 0;
}

min_node *min_tree_find(min_tree *tree, int key)
{
    if (!tree)
        return NULL;
    min_node temp = {.key = key};
    return RB_FIND(_MIN_TREE, &tree->rbt, &temp);
}

int min_tree_remove(min_tree *tree, int key)
{
    if (!tree)
        return 0;
    min_node *n = min_tree_find(tree, key);
    if (!n)
        return 0;
    RB_REMOVE(_MIN_TREE, &tree->rbt, n);
    return 1;
}

void min_tree_update(min_tree *tree, int key, double new_val)
{
    if (!tree || !isfinite(new_val))
        return;
    min_node *n = min_tree_find(tree, key);
    if (n) {
        n->val = new_val;
        for (min_node *curr = n; curr != NULL; curr = RB_PARENT(curr, link)) {
            augment_node(curr);
        }
    }
}

double min_tree_query(min_tree *tree, int low_key, int high_key)
{
    if (!tree || low_key > high_key)
        return INFINITY;

    min_node *curr = RB_ROOT(&tree->rbt);
    while (curr && (curr->key < low_key || curr->key > high_key)) {
        curr = (curr->key < low_key) ? RB_RIGHT(curr, link) : RB_LEFT(curr, link);
    }
    if (!curr)
        return INFINITY;

    double res = curr->val;
    for (min_node *u = RB_LEFT(curr, link); u != NULL;) {
        if (u->key >= low_key) {
            if (u->val < res)
                res = u->val;
            if (RB_RIGHT(u, link) && RB_RIGHT(u, link)->min_val < res)
                res = RB_RIGHT(u, link)->min_val;
            u = RB_LEFT(u, link);
        } else {
            u = RB_RIGHT(u, link);
        }
    }
    for (min_node *u = RB_RIGHT(curr, link); u != NULL;) {
        if (u->key <= high_key) {
            if (u->val < res)
                res = u->val;
            if (RB_LEFT(u, link) && RB_LEFT(u, link)->min_val < res)
                res = RB_LEFT(u, link)->min_val;
            u = RB_RIGHT(u, link);
        } else {
            u = RB_LEFT(u, link);
        }
    }
    return res;
}

void min_tree_destroy(min_tree *tree)
{
    if (tree) {
        RB_INIT(&tree->rbt);
    }
}

static void graph_node(min_node *node, FILE *stream)
{
    fprintf(stream, "  \"node%p\" [fillcolor=\"%s\", label=\"{{ key: %d } | { val: %.2f | min_val: %.2f }}\"];\n", (void *)node,
            RB_COLOR(node, link) == RB_BLACK ? "#000000" : "#aa0000", node->key, node->val, node->min_val);
    if (RB_LEFT(node, link)) {
        fprintf(stream, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)RB_LEFT(node, link));
    }
    if (RB_RIGHT(node, link)) {
        fprintf(stream, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)RB_RIGHT(node, link));
    }
}

void min_tree_graph(min_tree *tree, FILE *stream)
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

        min_node *node;
        RB_FOREACH(node, _MIN_TREE, &tree->rbt)
        {
            graph_node(node, stream);
        }
        fprintf(stream, "}\n");
    }
}
