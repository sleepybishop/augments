#ifndef DYNAMIC_HULL_H
#define DYNAMIC_HULL_H

#include "treap.h"
#include <stddef.h>
#include <stdio.h>

typedef struct dyn_hull_node {
    TREAP_ENTRY(dyn_hull_node) link;
    double x, y;
    struct dyn_hull_node *max_x_node;
    struct dyn_hull_node *min_x_node;

    size_t size;
    int is_swallowed;
    struct dyn_hull_node *L_tangent;
    struct dyn_hull_node *R_tangent;
} dyn_hull_node;

typedef struct dyn_hull_tree {
    TREAP_HEAD(dyn_hull_treap, dyn_hull_node) trt;
    uint64_t prng_state[2];
} dyn_hull_tree;

typedef void (*dyn_hull_cb)(dyn_hull_node *node, void *arg);

void dyn_hull_init(dyn_hull_tree *tree);
/* for an existing x-coordinate, only the highest y-coordinate is retained;
 * returns 0 if inserted, 1 if dominated, and -1 on invalid args */
int dyn_hull_insert(dyn_hull_tree *tree, dyn_hull_node *node, double x, double y);
void dyn_hull_remove(dyn_hull_tree *tree, double x, double y);
void dyn_hull_destroy(dyn_hull_tree *tree);
/* visits the upper boundary in increasing x; a near-collinear vertex may
 * be omitted when it lies within tolerance of its two emitted neighbors */
void dyn_hull_foreach(dyn_hull_tree *tree, dyn_hull_cb cb, void *arg);
void dyn_hull_query(dyn_hull_tree *tree, FILE *stream);

void dyn_hull_graph(dyn_hull_tree *tree, FILE *stream);

#endif
