#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "order_statistic.h"

static int node_cmp(struct os_node *a, struct os_node *b)
{
    if (a->key < b->key)
        return -1;
    if (a->key > b->key)
        return 1;
    return 0;
}

static void augment_node(os_node *node)
{
    if (!node)
        return;

    os_node *l = RB_LEFT(node, link);
    os_node *r = RB_RIGHT(node, link);
    node->size = 1 + (l ? l->size : 0) + (r ? r->size : 0);
}

#undef RB_AUGMENT
#define RB_AUGMENT augment_node
RB_GENERATE_STATIC(os_tree_rb, os_node, link, node_cmp)

void os_tree_init(os_tree *tree)
{
    if (!tree)
        return;
    RB_INIT(&tree->rbt);
}

static void create_node(os_node *n, int key)
{
    memset(n, 0, sizeof(*n));
    n->key = key;
    n->size = 1;
}

int os_tree_add(os_tree *tree, os_node *n, int key)
{
    if (!tree || !n)
        return -1;
    os_node candidate;
    create_node(&candidate, key);
    return RB_INSERT_PREPARED(os_tree_rb, &tree->rbt, n, &candidate) ? 1 : 0;
}

os_node *os_tree_find(os_tree *tree, int key)
{
    if (!tree)
        return NULL;
    os_node temp = {.key = key};
    return RB_FIND(os_tree_rb, &tree->rbt, &temp);
}

int os_tree_remove(os_tree *tree, int key)
{
    if (!tree)
        return 0;
    os_node *n = os_tree_find(tree, key);
    if (!n)
        return 0;
    RB_REMOVE(os_tree_rb, &tree->rbt, n);
    return 1;
}

os_node *os_tree_select(os_tree *tree, size_t rank)
{
    if (!tree)
        return NULL;
    os_node *curr = RB_ROOT(&tree->rbt);
    while (curr) {
        size_t left_size = RB_LEFT(curr, link) ? RB_LEFT(curr, link)->size : 0;
        if (rank == left_size)
            return curr;
        if (rank < left_size) {
            curr = RB_LEFT(curr, link);
        } else {
            rank -= (left_size + 1);
            curr = RB_RIGHT(curr, link);
        }
    }
    return NULL;
}

size_t os_tree_rank(os_tree *tree, int key)
{
    if (!tree)
        return (size_t)-1;

    size_t r = 0;
    os_node *curr = RB_ROOT(&tree->rbt);
    while (curr) {
        size_t left_size = RB_LEFT(curr, link) ? RB_LEFT(curr, link)->size : 0;
        if (key < curr->key) {
            curr = RB_LEFT(curr, link);
        } else if (key > curr->key) {
            r += left_size + 1;
            curr = RB_RIGHT(curr, link);
        } else {
            return r + left_size;
        }
    }
    return (size_t)-1;
}

void os_tree_destroy(os_tree *tree)
{
    if (tree) {
        RB_INIT(&tree->rbt);
    }
}

static void graph_node(os_node *node, FILE *stream)
{
    fprintf(stream, "  \"node%p\" [fillcolor=\"%s\", label=\"{{ key: %d } | { size: %zu }}\"];\n", (void *)node,
            RB_COLOR(node, link) == RB_BLACK ? "#000000" : "#aa0000", node->key, node->size);
    if (RB_LEFT(node, link)) {
        fprintf(stream, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)RB_LEFT(node, link));
    }
    if (RB_RIGHT(node, link)) {
        fprintf(stream, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)RB_RIGHT(node, link));
    }
}

void os_tree_graph(os_tree *tree, FILE *stream)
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

        os_node *node;
        RB_FOREACH(node, os_tree_rb, &tree->rbt)
        {
            graph_node(node, stream);
        }
        fprintf(stream, "}\n");
    }
}
