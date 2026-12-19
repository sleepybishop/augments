#ifndef LCP_TREE_H
#define LCP_TREE_H

#include "tree.h"
#include <stddef.h>
#include <stdio.h>

typedef struct lcp_node {
    RB_ENTRY(lcp_node) link;
    char *str;

    /* augmentation */
    char *min_str;
    char *max_str;
    size_t lcp;
} lcp_node;

typedef struct lcp_tree {
    RB_HEAD(lcp_tree_rb, lcp_node) rbt;
} lcp_tree;

void lcp_tree_init(lcp_tree *tree);
/* The string is borrowed and must remain alive and unchanged while inserted. */
int lcp_tree_add(lcp_tree *tree, lcp_node *node, const char *str);
int lcp_tree_remove(lcp_tree *tree, const char *str);
size_t lcp_tree_query(lcp_tree *tree);
void lcp_tree_destroy(lcp_tree *tree);
void lcp_tree_graph(lcp_tree *tree, FILE *stream);

#endif
