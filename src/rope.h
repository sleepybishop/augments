#ifndef ROPE_H
#define ROPE_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "treap.h"

typedef struct rope_node {
    TREAP_ENTRY(rope_node) link;
    char val;
    size_t size;
} rope_node;

typedef struct rope {
    TREAP_HEAD(rope_treap, rope_node) trt;
    uint64_t prng_state[2];
} rope;

void rope_init(rope *r);
/* returns -1 if index is greater than the current length or arguments are invalid */
int rope_insert(rope *r, rope_node *node, size_t index, char val);
int rope_remove(rope *r, size_t index);
char rope_query(rope *r, size_t index);
void rope_destroy(rope *r);
void rope_graph(rope *r, FILE *stream);

#endif
