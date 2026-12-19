#ifndef HASHTREE_H
#define HASHTREE_H

#include "tree.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct hash_tree_node {
    RB_ENTRY(hash_tree_node) link;
    size_t key;
    char val;

    /* augmentation fields */
    uint64_t hash;
    uint64_t b_pow;
} hash_tree_node;

typedef struct hash_tree_tree {
    RB_HEAD(hash_tree_rb, hash_tree_node) rbt;
} hash_tree_tree;

void hash_tree_init(hash_tree_tree *tree);
/* Returns 0 on insertion, 1 for a duplicate key, and -1 for invalid arguments. */
int hash_tree_insert(hash_tree_tree *tree, hash_tree_node *node, size_t key, char val);
int hash_tree_remove(hash_tree_tree *tree, size_t key);
hash_tree_node *hash_tree_find(hash_tree_tree *tree, size_t key);
uint64_t hash_tree_hash(hash_tree_tree *tree);
void hash_tree_destroy(hash_tree_tree *tree);
void hash_tree_graph(hash_tree_tree *tree, FILE *stream);

#endif
