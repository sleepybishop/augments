#include <string.h>
#include "euler_tour.h"
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include "prng.h"

static int edge_cmp(edge_map_node *a, edge_map_node *b)
{
    if (a->key < b->key)
        return -1;
    if (a->key > b->key)
        return 1;
    return 0;
}

#undef TREAP_AUGMENT
#define TREAP_AUGMENT(x)                                                                                                           \
    do {                                                                                                                           \
    } while (0)
TREAP_GENERATE(edge_map_treap, edge_map_node, link, edge_cmp)

static void edge_map_insert_edge(euler_tour *et, int u, int v, ett_node *ptr, edge_map_node *node)
{
    node->key = ((uint64_t)u << 32) | (uint32_t)v;
    node->ptr = ptr;
    TREAP_PRIO(node, link) = (uint32_t)next_xoroshiro(et->prng_state);
    edge_map_treap_TREAP_INSERT(&et->edge_map, node);
}

static ett_node *edge_map_find_edge(euler_tour *et, int u, int v)
{
    edge_map_node search = {.key = ((uint64_t)u << 32) | (uint32_t)v};
    edge_map_node *res = edge_map_treap_TREAP_FIND(&et->edge_map, &search);
    return res ? res->ptr : NULL;
}

static void edge_map_remove_edge(euler_tour *et, int u, int v)
{
    edge_map_node search = {.key = ((uint64_t)u << 32) | (uint32_t)v};
    edge_map_node *res = edge_map_treap_TREAP_FIND(&et->edge_map, &search);
    if (res) {
        edge_map_treap_TREAP_REMOVE(&et->edge_map, res);
    }
}

/* --- EULER TOUR IMPLICIT TREAP --- */

static void ett_augment(ett_node *node)
{
    if (!node)
        return;
    node->size = 1;
    if (TREAP_LEFT(node, link))
        node->size += TREAP_LEFT(node, link)->size;
    if (TREAP_RIGHT(node, link))
        node->size += TREAP_RIGHT(node, link)->size;
}

#undef TREAP_AUGMENT
#define TREAP_AUGMENT(x) ett_augment(x)

static ett_node *ett_merge(ett_node *l, ett_node *r)
{
    if (!l)
        return r;
    if (!r)
        return l;

    if (TREAP_PRIO(l, link) > TREAP_PRIO(r, link)) {
        ett_node *merged_right = ett_merge(TREAP_RIGHT(l, link), r);
        TREAP_RIGHT(l, link) = merged_right;
        if (merged_right)
            TREAP_PARENT(merged_right, link) = l;
        ett_augment(l);
        return l;
    } else {
        ett_node *merged_left = ett_merge(l, TREAP_LEFT(r, link));
        TREAP_LEFT(r, link) = merged_left;
        if (merged_left)
            TREAP_PARENT(merged_left, link) = r;
        ett_augment(r);
        return r;
    }
}

static void ett_split(ett_node *node, size_t k, ett_node **l, ett_node **r)
{
    if (!node) {
        *l = *r = NULL;
        return;
    }

    size_t left_sz = TREAP_LEFT(node, link) ? TREAP_LEFT(node, link)->size : 0;

    if (left_sz >= k) {
        ett_split(TREAP_LEFT(node, link), k, l, &TREAP_LEFT(node, link));
        if (TREAP_LEFT(node, link))
            TREAP_PARENT(TREAP_LEFT(node, link), link) = node;
        ett_augment(node);
        *r = node;
        if (*r)
            TREAP_PARENT(*r, link) = NULL;
    } else {
        ett_split(TREAP_RIGHT(node, link), k - left_sz - 1, &TREAP_RIGHT(node, link), r);
        if (TREAP_RIGHT(node, link))
            TREAP_PARENT(TREAP_RIGHT(node, link), link) = node;
        ett_augment(node);
        *l = node;
        if (*l)
            TREAP_PARENT(*l, link) = NULL;
    }
}

static void create_ett_node(euler_tour *et, ett_node *node, int u, int v)
{
    node->u = u;
    node->v = v;
    node->size = 1;
    TREAP_LEFT(node, link) = TREAP_RIGHT(node, link) = TREAP_PARENT(node, link) = NULL;
    TREAP_PRIO(node, link) = (uint32_t)next_xoroshiro(et->prng_state);
}

void euler_tour_init(euler_tour *et, size_t max_vertices, ett_node **vertex_nodes_buf)
{
    if (!et)
        return;

    TREAP_INIT(&et->trt);
    TREAP_INIT(&et->edge_map);
    et->max_vertices = 0;
    et->vertex_nodes = NULL;

    if (max_vertices > INT_MAX || (max_vertices != 0 && !vertex_nodes_buf))
        return;

    et->max_vertices = max_vertices;
    et->vertex_nodes = vertex_nodes_buf;
    uint64_t seed = 0x123456789ULL;
    et->prng_state[0] = splitmix64(&seed);
    et->prng_state[1] = splitmix64(&seed);

    if (et->vertex_nodes) {
        for (size_t i = 0; i < max_vertices; i++) {
            if (et->vertex_nodes[i])
                create_ett_node(et, et->vertex_nodes[i], (int)i, (int)i);
        }
    }
}

static ett_node *find_root(ett_node *node)
{
    if (!node)
        return NULL;
    while (TREAP_PARENT(node, link)) {
        node = TREAP_PARENT(node, link);
    }
    return node;
}

static size_t get_rank(ett_node *node)
{
    size_t rank = TREAP_LEFT(node, link) ? TREAP_LEFT(node, link)->size : 0;
    while (TREAP_PARENT(node, link)) {
        ett_node *p = TREAP_PARENT(node, link);
        if (node == TREAP_RIGHT(p, link)) {
            rank += 1 + (TREAP_LEFT(p, link) ? TREAP_LEFT(p, link)->size : 0);
        }
        node = p;
    }
    return rank;
}

int euler_tour_connected(euler_tour *et, int u, int v)
{
    if (!et || !et->vertex_nodes || u < 0 || v < 0 || (size_t)u >= et->max_vertices || (size_t)v >= et->max_vertices ||
        !et->vertex_nodes[u] || !et->vertex_nodes[v])
        return 0;
    return find_root(et->vertex_nodes[u]) == find_root(et->vertex_nodes[v]);
}

void euler_tour_link(euler_tour *et, int u, int v, ett_node *uv_node, ett_node *vu_node, edge_map_node *uv_map,
                     edge_map_node *vu_map)
{
    if (!et || !uv_node || !vu_node || !uv_map || !vu_map || u < 0 || v < 0 || (size_t)u >= et->max_vertices ||
        (size_t)v >= et->max_vertices || !et->vertex_nodes || !et->vertex_nodes[u] || !et->vertex_nodes[v])
        return;
    if (euler_tour_connected(et, u, v))
        return;

    ett_node *u_node = et->vertex_nodes[u];
    size_t u_rank = get_rank(u_node);
    ett_node *u_root = find_root(u_node);
    ett_node *u_L, *u_R;
    ett_split(u_root, u_rank, &u_L, &u_R);
    u_root = ett_merge(u_R, u_L);

    ett_node *v_node = et->vertex_nodes[v];
    size_t v_rank = get_rank(v_node);
    ett_node *v_root = find_root(v_node);
    ett_node *v_L, *v_R;
    ett_split(v_root, v_rank, &v_L, &v_R);
    v_root = ett_merge(v_R, v_L);

    create_ett_node(et, uv_node, u, v);
    create_ett_node(et, vu_node, v, u);

    edge_map_insert_edge(et, u, v, uv_node, uv_map);
    edge_map_insert_edge(et, v, u, vu_node, vu_map);

    ett_node *merged = ett_merge(u_root, uv_node);
    merged = ett_merge(merged, v_root);
    (void)ett_merge(merged, vu_node);
}

void euler_tour_cut(euler_tour *et, int u, int v)
{
    if (!euler_tour_connected(et, u, v))
        return;

    ett_node *e1 = edge_map_find_edge(et, u, v);
    ett_node *e2 = edge_map_find_edge(et, v, u);
    if (!e1 || !e2)
        return;

    size_t rank1 = get_rank(e1);
    size_t rank2 = get_rank(e2);

    if (rank1 > rank2) {
        e1 = e2;
        size_t tmp_r = rank1;
        rank1 = rank2;
        rank2 = tmp_r;
    }

    ett_node *root = find_root(e1);
    ett_node *A, *C;

    ett_split(root, rank2 + 1, &A, &C);

    ett_node *A_without_e2, *e2_node;
    ett_split(A, rank2, &A_without_e2, &e2_node);

    ett_node *A_e1, *B_node;
    ett_split(A_without_e2, rank1 + 1, &A_e1, &B_node);

    ett_node *A_final, *e1_node;
    ett_split(A_e1, rank1, &A_final, &e1_node);

    (void)ett_merge(A_final, C);

    edge_map_remove_edge(et, u, v);
    edge_map_remove_edge(et, v, u);
}

void euler_tour_destroy(euler_tour *et)
{
    if (!et)
        return;
    size_t max_vertices = et->max_vertices;
    ett_node **vertex_nodes = et->vertex_nodes;
    euler_tour_init(et, max_vertices, vertex_nodes);
}

static void graph_node(ett_node *node, FILE *f)
{
    if (!node)
        return;
    fprintf(f, "  \"node%p\" [fillcolor=\"#1b4f72\", label=\"{{ (%d, %d) | prio: %u } | { size: %zu }}\"];\n", (void *)node,
            node->u, node->v, TREAP_PRIO(node, link), node->size);

    if (TREAP_LEFT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)TREAP_LEFT(node, link));
        graph_node(TREAP_LEFT(node, link), f);
    }
    if (TREAP_RIGHT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)TREAP_RIGHT(node, link));
        graph_node(TREAP_RIGHT(node, link), f);
    }
}

void euler_tour_graph(euler_tour *et, FILE *stream)
{
    if (!stream)
        stream = stdout;
    if (et) {
        fprintf(stream, "digraph {\n");
        fprintf(stream,
                "graph [ranksep=\"0.25\", rankdir=\"TB\", fontname=\"Monofur\", bgcolor=\"transparent\", nodesep=\"0.125\"];\n");
        fprintf(stream, "node [fontname=\"Monofur\", color=\"#cccccc\", style=\"filled\", height=\"0\", width=\"1\", "
                        "shape=\"Mrecord\", fontcolor=\"#ffffff\"];\n");
        fprintf(stream,
                "edge [fontname=\"Monofur\", color=\"#cccccc\", arrowsize=\"0.80\", penwidth=\"2.0\", fontcolor=\"#cccccc\"];\n");

        ett_node **roots = malloc(et->max_vertices * sizeof(ett_node *));
        size_t root_count = 0;
        for (size_t i = 0; i < et->max_vertices; i++) {
            ett_node *r = find_root(et->vertex_nodes[i]);
            if (r) {
                int already_seen = 0;
                for (size_t j = 0; j < root_count; j++) {
                    if (roots[j] == r) {
                        already_seen = 1;
                        break;
                    }
                }
                if (!already_seen && r->size > 1) {
                    roots[root_count++] = r;
                    graph_node(r, stream);
                }
            }
        }
        free(roots);
        fprintf(stream, "}\n");
    }
}
