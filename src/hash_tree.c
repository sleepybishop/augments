#include "hash_tree.h"
#include <stdlib.h>
#include <stdio.h>

#define B_CONST 313ULL
#define M_CONST 1000000007ULL

static inline int hash_tree_cmp(hash_tree_node *a, hash_tree_node *b)
{
    if (a->key < b->key)
        return -1;
    if (a->key > b->key)
        return 1;
    return 0;
}

static void hash_tree_augment(hash_tree_node *node)
{
    if (!node)
        return;

    uint64_t l_hash = 0, r_hash = 0;
    uint64_t l_b = 1, r_b = 1;

    if (RB_LEFT(node, link)) {
        l_hash = RB_LEFT(node, link)->hash;
        l_b = RB_LEFT(node, link)->b_pow;
    }

    if (RB_RIGHT(node, link)) {
        r_hash = RB_RIGHT(node, link)->hash;
        r_b = RB_RIGHT(node, link)->b_pow;
    }

    uint64_t val_hash = ((uint64_t)(unsigned char)node->val * r_b) % M_CONST;
    uint64_t left_shifted = (l_hash * ((r_b * B_CONST) % M_CONST)) % M_CONST;

    node->hash = (left_shifted + val_hash + r_hash) % M_CONST;
    node->b_pow = (((l_b * B_CONST) % M_CONST) * r_b) % M_CONST;
}

#undef RB_AUGMENT
#define RB_AUGMENT(x) hash_tree_augment(x)

RB_GENERATE_STATIC(hash_tree_rb, hash_tree_node, link, hash_tree_cmp)

void hash_tree_init(hash_tree_tree *tree)
{
    if (!tree)
        return;
    RB_INIT(&tree->rbt);
}

int hash_tree_insert(hash_tree_tree *tree, hash_tree_node *node, size_t key, char val)
{
    if (!tree || !node)
        return -1;
    hash_tree_node candidate = {.key = key, .val = val, .hash = (uint64_t)(unsigned char)val % M_CONST, .b_pow = B_CONST};
    return RB_INSERT_PREPARED(hash_tree_rb, &tree->rbt, node, &candidate) ? 1 : 0;
}

int hash_tree_remove(hash_tree_tree *tree, size_t key)
{
    if (!tree)
        return 0;
    hash_tree_node search = {.key = key};
    hash_tree_node *node = RB_FIND(hash_tree_rb, &tree->rbt, &search);
    if (node) {
        RB_REMOVE(hash_tree_rb, &tree->rbt, node);
        return 1;
    }
    return 0;
}

hash_tree_node *hash_tree_find(hash_tree_tree *tree, size_t key)
{
    if (!tree)
        return NULL;
    hash_tree_node search = {.key = key};
    return RB_FIND(hash_tree_rb, &tree->rbt, &search);
}

uint64_t hash_tree_hash(hash_tree_tree *tree)
{
    if (!tree)
        return 0;
    hash_tree_node *root = RB_ROOT(&tree->rbt);
    return root ? root->hash : 0;
}

void hash_tree_destroy(hash_tree_tree *tree)
{
    if (tree) {
        RB_INIT(&tree->rbt);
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

static void graph_node(hash_tree_node *node, FILE *f)
{
    fprintf(f, "  \"node%p\" [fillcolor=\"%s\", label=\"{{ key: %zu | val: '", (void *)node,
            RB_COLOR(node, link) == RB_BLACK ? "#000000" : "#aa0000", node->key);
    write_dot_char(f, (unsigned char)node->val);
    fprintf(f, "' } | { hash: %llu }}\"];\n", (unsigned long long)node->hash);

    if (RB_LEFT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)RB_LEFT(node, link));
        graph_node(RB_LEFT(node, link), f);
    }
    if (RB_RIGHT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)RB_RIGHT(node, link));
        graph_node(RB_RIGHT(node, link), f);
    }
}

void hash_tree_graph(hash_tree_tree *tree, FILE *stream)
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

        if (RB_ROOT(&tree->rbt)) {
            graph_node(RB_ROOT(&tree->rbt), stream);
        }
        fprintf(stream, "}\n");
    }
}
