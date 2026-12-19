#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "interval_tree.h"

static int node_cmp(struct itree_node *a, struct itree_node *b)
{
    if (a->low < b->low)
        return -1;
    if (a->low > b->low)
        return 1;
    if (a->high > b->high)
        return -1;
    if (a->high < b->high)
        return 1;
    if (a->id < b->id)
        return -1;
    if (a->id > b->id)
        return 1;
    return 0;
}

static void augment_node(itree_node *node)
{
    if (!node)
        return;

    itree_node *l = RB_LEFT(node, link);
    itree_node *r = RB_RIGHT(node, link);

    node->max = node->high;
    if (l && l->max > node->max)
        node->max = l->max;
    if (r && r->max > node->max)
        node->max = r->max;
}

#undef RB_AUGMENT
#define RB_AUGMENT augment_node
RB_GENERATE_STATIC(itree_rb, itree_node, link, node_cmp)

void interval_tree_init(itree *tree)
{
    if (!tree)
        return;
    RB_INIT(&tree->rbt);
}

static void create_node(itree_node *n, size_t low, size_t high, size_t id)
{
    memset(n, 0, sizeof(*n));
    n->id = id;
    n->low = low;
    n->high = high;
    n->max = high;
}

int interval_tree_add(itree *tree, itree_node *n, size_t low, size_t high, size_t id)
{
    if (!tree || !n || low > high || id == SIZE_MAX)
        return -1;

    itree_node candidate;
    create_node(&candidate, low, high, id);
    return RB_INSERT_PREPARED(itree_rb, &tree->rbt, n, &candidate) ? 1 : 0;
}

struct find_ctx {
    size_t low;
    size_t high;
    int overlaps;
    itree_cb cb;
    void *arg;
    int stop;
};

static void find_nodes_helper(itree_node *node, struct find_ctx *ctx)
{
    if (!node || ctx->stop)
        return;

    size_t min_required_max = ctx->overlaps ? ctx->low : ctx->high;
    if (node->max < min_required_max)
        return;

    /* descend left only if matches are possible */
    if (RB_LEFT(node, link) && RB_LEFT(node, link)->max >= min_required_max) {
        find_nodes_helper(RB_LEFT(node, link), ctx);
    }

    if (ctx->stop)
        return;

    /* check if current node matches */
    int is_match =
        ctx->overlaps ? (ctx->low <= node->high && ctx->high >= node->low) : (node->low <= ctx->low && ctx->high <= node->high);

    if (is_match) {
        if (ctx->cb(node, ctx->arg) != 0) {
            ctx->stop = 1;
            return;
        }
    }

    /* descend right only if node->low does not exceed the upper search bound */
    if (RB_RIGHT(node, link)) {
        size_t max_allowed_low = ctx->overlaps ? ctx->high : ctx->low;
        if (node->low <= max_allowed_low) {
            find_nodes_helper(RB_RIGHT(node, link), ctx);
        }
    }
}

void interval_tree_find(itree *tree, size_t low, size_t high, int overlaps, itree_cb cb, void *arg)
{
    if (tree && cb && low <= high) {
        struct find_ctx ctx = {.low = low, .high = high, .overlaps = overlaps != 0, .cb = cb, .arg = arg, .stop = 0};
        find_nodes_helper(RB_ROOT(&tree->rbt), &ctx);
    }
}

int interval_tree_remove(itree *tree, size_t low, size_t high, size_t id)
{
    /* remove specific node with (low, high, id), or all matching bounds when id is SIZE_MAX */
    if (!tree || low > high)
        return 0;

    itree_node search = {.low = low, .high = high, .id = id == SIZE_MAX ? 0 : id};
    itree_node *node = RB_NFIND(itree_rb, &tree->rbt, &search);
    if (id != SIZE_MAX) {
        if (!node || node_cmp(node, &search) != 0)
            return 0;
        RB_REMOVE(itree_rb, &tree->rbt, node);
        return 1;
    }

    int removed = 0;
    while (node && node->low == low && node->high == high) {
        itree_node *next = RB_NEXT(itree_rb, &tree->rbt, node);
        RB_REMOVE(itree_rb, &tree->rbt, node);
        removed++;
        node = next;
    }
    return removed;
}

void interval_tree_destroy(itree *tree)
{
    if (tree) {
        RB_INIT(&tree->rbt);
    }
}

static void graph_node(itree_node *node, FILE *stream)
{
    fprintf(stream, "  \"node%p\" [fillcolor=\"%s\", label=\"{{ node: %zu} | {%zu | %zu | {%zu} }}\"];\n", (void *)node,
            RB_COLOR(node, link) == RB_BLACK ? "#000000" : "#aa0000", node->id, node->low, node->high, node->max);
    if (RB_LEFT(node, link)) {
        fprintf(stream, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)RB_LEFT(node, link));
    }
    if (RB_RIGHT(node, link)) {
        fprintf(stream, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)RB_RIGHT(node, link));
    }
}

void interval_tree_graph(itree *tree, FILE *stream)
{
    if (!stream)
        stream = stdout;
    if (tree) {
        fprintf(stream, "digraph {\n");
        fprintf(stream,
                "graph [ranksep=\"0.25\", rankdir=\"LR\", fontname=\"Monofur\", bgcolor=\"transparent\", nodesep=\"0.125\"];\n");
        fprintf(stream, "node [fontname=\"Monofur\", color=\"#cccccc\", style=\"filled\", height=\"0\", width=\"1\", "
                        "shape=\"Mrecord\", fontcolor=\"#ffffff\"];\n");
        fprintf(stream,
                "edge [fontname=\"Monofur\", color=\"#cccccc\", arrowsize=\"0.80\", penwidth=\"2.0\", fontcolor=\"#cccccc\"];\n");

        itree_node *node;
        RB_FOREACH(node, itree_rb, &tree->rbt)
        {
            graph_node(node, stream);
        }
        fprintf(stream, "}\n");
    }
}
