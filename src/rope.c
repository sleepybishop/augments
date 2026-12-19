#include <inttypes.h>
#include "rope.h"
#include <stdlib.h>
#include <stdio.h>
#include "prng.h"
#include <string.h>

TREAP_GENERATE_IMPLICIT(rope, rope_node, link, size)

void rope_init(rope *r)
{
    if (!r)
        return;
    TREAP_INIT(&r->trt);
    uint64_t seed = 0x123456789ULL;
    r->prng_state[0] = splitmix64(&seed);
    r->prng_state[1] = splitmix64(&seed);
}

int rope_insert(rope *r, rope_node *node, size_t index, char val)
{
    if (!r || !node)
        return -1;
    rope_node *root = TREAP_ROOT(&r->trt);
    if (index > (root ? root->size : 0))
        return -1;

    node->val = val;
    node->size = 1;
    TREAP_LEFT(node, link) = TREAP_RIGHT(node, link) = TREAP_PARENT(node, link) = NULL;
    TREAP_PRIO(node, link) = next_xoroshiro(r->prng_state);

    rope_node *l = NULL, *right = NULL;
    rope_split(TREAP_ROOT(&r->trt), index, &l, &right);

    rope_node *merged = rope_merge(l, node);
    merged = rope_merge(merged, right);

    TREAP_ROOT(&r->trt) = merged;
    if (merged)
        TREAP_PARENT(merged, link) = NULL;
    return 0;
}

int rope_remove(rope *r, size_t index)
{
    if (!r)
        return -1;
    rope_node *root = TREAP_ROOT(&r->trt);
    if (!root || index >= root->size)
        return -1;

    rope_node *l = NULL, *mid_r = NULL;
    rope_split(root, index, &l, &mid_r);

    rope_node *mid = NULL, *right = NULL;
    rope_split(mid_r, 1, &mid, &right);

    rope_node *merged = rope_merge(l, right);
    TREAP_ROOT(&r->trt) = merged;
    if (merged)
        TREAP_PARENT(merged, link) = NULL;

    return 0;
}

char rope_query(rope *r, size_t index)
{
    if (!r)
        return '\0';
    rope_node *node = TREAP_ROOT(&r->trt);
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

void rope_destroy(rope *r)
{
    if (r) {
        TREAP_INIT(&r->trt);
    }
}

static void write_dot_char(FILE *f, unsigned char c)
{
    if (c < 0x20 || c >= 0x7f || c == '\\') {
        fprintf(f, "\\\\x%02x", c);
    } else if (c == '"' || c == '{' || c == '}' || c == '|' || c == '<' || c == '>') {
        fputc('\\', f);
        fputc(c, f);
    } else {
        fputc(c, f);
    }
}

static void graph_node(rope_node *node, FILE *f)
{
    fprintf(f, "  \"node%p\" [fillcolor=\"#1b4f72\", label=\"{{ val: '", (void *)node);
    write_dot_char(f, (unsigned char)node->val);
    fprintf(f, "' | prio: %" PRIu32 " } | { size: %zu }}\"];\n", TREAP_PRIO(node, link), node->size);

    if (TREAP_LEFT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)TREAP_LEFT(node, link));
        graph_node(TREAP_LEFT(node, link), f);
    }
    if (TREAP_RIGHT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)TREAP_RIGHT(node, link));
        graph_node(TREAP_RIGHT(node, link), f);
    }
}

void rope_graph(rope *r, FILE *stream)
{
    if (!stream)
        stream = stdout;
    if (r) {
        fprintf(stream, "digraph {\n");
        fprintf(stream,
                "graph [ranksep=\"0.25\", rankdir=\"TB\", fontname=\"Monofur\", bgcolor=\"transparent\", nodesep=\"0.125\"];\n");
        fprintf(stream, "node [fontname=\"Monofur\", color=\"#cccccc\", style=\"filled\", height=\"0\", width=\"1\", "
                        "shape=\"Mrecord\", fontcolor=\"#ffffff\"];\n");
        fprintf(stream,
                "edge [fontname=\"Monofur\", color=\"#cccccc\", arrowsize=\"0.80\", penwidth=\"2.0\", fontcolor=\"#cccccc\"];\n");

        if (TREAP_ROOT(&r->trt)) {
            graph_node(TREAP_ROOT(&r->trt), stream);
        }
        fprintf(stream, "}\n");
    }
}
