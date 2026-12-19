#include "lcp_tree.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static inline int lcp_cmp(lcp_node *a, lcp_node *b)
{
    return strcmp(a->str, b->str);
}

static size_t calc_lcp(const char *a, const char *b)
{
    if (!a || !b)
        return 0;
    size_t i = 0;
    while (a[i] && b[i] && a[i] == b[i])
        i++;
    return i;
}

static void lcp_augment(lcp_node *node)
{
    if (!node)
        return;

    char *min_s = node->str;
    char *max_s = node->str;

    if (RB_LEFT(node, link)) {
        min_s = RB_LEFT(node, link)->min_str;
    }
    if (RB_RIGHT(node, link)) {
        max_s = RB_RIGHT(node, link)->max_str;
    }

    /* prepared insertion initializes these endpoints before any augmentation */
    if (node->min_str == min_s && node->max_str == max_s)
        return;

    node->min_str = min_s;
    node->max_str = max_s;
    node->lcp = calc_lcp(min_s, max_s);
}

#undef RB_AUGMENT
#define RB_AUGMENT(x) lcp_augment(x)

RB_GENERATE_STATIC(lcp_tree_rb, lcp_node, link, lcp_cmp)

void lcp_tree_init(lcp_tree *tree)
{
    if (!tree)
        return;
    RB_INIT(&tree->rbt);
}

int lcp_tree_add(lcp_tree *tree, lcp_node *node, const char *str)
{
    if (!tree || !node || !str)
        return -1;
    lcp_node candidate = {.str = (char *)str, .min_str = (char *)str, .max_str = (char *)str, .lcp = strlen(str)};
    return RB_INSERT_PREPARED(lcp_tree_rb, &tree->rbt, node, &candidate) ? 1 : 0;
}

int lcp_tree_remove(lcp_tree *tree, const char *str)
{
    if (!tree || !str)
        return 0;
    lcp_node search;
    search.str = (char *)str;
    lcp_node *node = RB_FIND(lcp_tree_rb, &tree->rbt, &search);
    if (node) {
        RB_REMOVE(lcp_tree_rb, &tree->rbt, node);
        return 1;
    }
    return 0;
}

size_t lcp_tree_query(lcp_tree *tree)
{
    if (!tree)
        return 0;
    lcp_node *root = RB_ROOT(&tree->rbt);
    return root ? root->lcp : 0;
}

void lcp_tree_destroy(lcp_tree *tree)
{
    if (tree) {
        RB_INIT(&tree->rbt);
    }
}

static void write_dot_str(FILE *f, const char *s)
{
    if (!s)
        return;
    size_t fragment = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        /* split only between escaped characters, well below DOT's token limit */
        if (fragment++ == 256) {
            fputs("\" +\n\"", f);
            fragment = 1;
        }
        if (*p < 0x20 || *p >= 0x7f || *p == '\\') {
            fprintf(f, "\\\\x%02x", *p);
        } else if (*p == '"' || *p == '{' || *p == '}' || *p == '|' || *p == '<' || *p == '>' || *p == ' ') {
            fputc('\\', f);
            fputc(*p, f);
        } else {
            fputc(*p, f);
        }
    }
}

static void graph_node(lcp_node *node, FILE *f)
{
    fprintf(f, "  \"node%p\" [fillcolor=\"%s\", label=\"{{ str: '", (void *)node,
            RB_COLOR(node, link) == RB_BLACK ? "#000000" : "#aa0000");
    write_dot_str(f, node->str);
    fprintf(f, "' | lcp: %zu } | { min: '", node->lcp);
    write_dot_str(f, node->min_str);
    fprintf(f, "' | max: '");
    write_dot_str(f, node->max_str);
    fprintf(f, "' }}\"];\n");

    if (RB_LEFT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)RB_LEFT(node, link));
        graph_node(RB_LEFT(node, link), f);
    }
    if (RB_RIGHT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)RB_RIGHT(node, link));
        graph_node(RB_RIGHT(node, link), f);
    }
}

void lcp_tree_graph(lcp_tree *tree, FILE *stream)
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
