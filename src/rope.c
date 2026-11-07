#include "rope.h"
#include <stdlib.h>
#include <stdio.h>
#include "prng.h"
#include <string.h>

TREAP_GENERATE_IMPLICIT(rope, rope_node, link, size)

void rope_init(rope *rope)
{
    if (!rope)
        return;
    TREAP_INIT(&rope->trt);
    uint64_t seed = 0x123456789ULL;
    rope->prng_state[0] = splitmix64(&seed);
    rope->prng_state[1] = splitmix64(&seed);
}

int rope_insert(rope *rope, rope_node *node, size_t index, char val)
{
    if (!rope || !node)
        return -1;
    rope_node *root = TREAP_ROOT(&rope->trt);
    if (index > (root ? root->size : 0))
        return -1;

    node->val = val;
    node->size = 1;
    TREAP_LEFT(node, link) = TREAP_RIGHT(node, link) = TREAP_PARENT(node, link) = NULL;
    TREAP_PRIO(node, link) = next_xoroshiro(rope->prng_state);

    rope_node *l = NULL, *r = NULL;
    rope_split(TREAP_ROOT(&rope->trt), index, &l, &r);

    rope_node *merged = rope_merge(l, node);
    merged = rope_merge(merged, r);

    TREAP_ROOT(&rope->trt) = merged;
    if (merged)
        TREAP_PARENT(merged, link) = NULL;
    return 0;
}

int rope_remove(rope *rope, size_t index)
{
    if (!rope)
        return -1;
    rope_node *root = TREAP_ROOT(&rope->trt);
    if (!root || index >= root->size)
        return -1;

    rope_node *l = NULL, *mid_r = NULL;
    rope_split(root, index, &l, &mid_r);

    rope_node *mid = NULL, *r = NULL;
    rope_split(mid_r, 1, &mid, &r);

    rope_node *merged = rope_merge(l, r);
    TREAP_ROOT(&rope->trt) = merged;
    if (merged)
        TREAP_PARENT(merged, link) = NULL;

    return 0;
}

char rope_query(rope *rope, size_t index)
{
    if (!rope)
        return '\0';
    rope_node *node = TREAP_ROOT(&rope->trt);
    if (!node || index >= node->size)
        return '\0';

    while (node) {
        size_t left_sz = TREAP_LEFT(node, link) ? TREAP_LEFT(node, link)->size : 0;
        if (index == left_sz)
            return node->val;
        if (index < left_sz) {
            node = TREAP_LEFT(node, link);
        } else {
            index -= left_sz + 1;
            node = TREAP_RIGHT(node, link);
        }
    }
    return '\0';
}

void rope_destroy(rope *rope)
{
    if (rope) {
        TREAP_INIT(&rope->trt);
    }
}

static void graph_node(rope_node *node, FILE *f)
{
    fprintf(f, "  \"node%p\" [fillcolor=\"#1b4f72\", label=\"{{ val: '%c' | prio: %u } | { size: %zu }}\"];\n", (void *)node,
            node->val, TREAP_PRIO(node, link), node->size);

    if (TREAP_LEFT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)TREAP_LEFT(node, link));
        graph_node(TREAP_LEFT(node, link), f);
    }
    if (TREAP_RIGHT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)TREAP_RIGHT(node, link));
        graph_node(TREAP_RIGHT(node, link), f);
    }
}

void rope_graph(rope *rope, FILE *stream)
{
    if (!stream)
        stream = stdout;
    if (rope) {
        fprintf(stream, "digraph {\n");
        fprintf(stream,
                "graph [ranksep=\"0.25\", rankdir=\"TB\", fontname=\"Monofur\", bgcolor=\"transparent\", nodesep=\"0.125\"];\n");
        fprintf(stream, "node [fontname=\"Monofur\", color=\"#cccccc\", style=\"filled\", height=\"0\", width=\"1\", "
                        "shape=\"Mrecord\", fontcolor=\"#ffffff\"];\n");
        fprintf(stream,
                "edge [fontname=\"Monofur\", color=\"#cccccc\", arrowsize=\"0.80\", penwidth=\"2.0\", fontcolor=\"#cccccc\"];\n");

        if (TREAP_ROOT(&rope->trt)) {
            graph_node(TREAP_ROOT(&rope->trt), stream);
        }
        fprintf(stream, "}\n");
    }
}
