#include <inttypes.h>
#include "dynamic_hull.h"
#include "hull_orientation.h"
#include "prng.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

static int dyn_hull_cmp(dyn_hull_node *a, dyn_hull_node *b)
{
    if (a->x < b->x)
        return -1;
    if (a->x > b->x)
        return 1;
    return 0;
}

static int ccw(dyn_hull_node *a, dyn_hull_node *b, dyn_hull_node *c)
{
    return hull_orientation_strict(a->x, a->y, b->x, b->y, c->x, c->y);
}

static dyn_hull_node *tangent_from_right(dyn_hull_node *curr, dyn_hull_node *q)
{
    dyn_hull_node *best = curr;
    while (curr) {
        if (!TREAP_LEFT(curr, link) && !TREAP_RIGHT(curr, link))
            return curr;

        if (curr->is_swallowed) {
            if (ccw(curr->L_tangent, curr->R_tangent, q) >= 0) {
                best = curr->L_tangent;
                curr = TREAP_LEFT(curr, link);
            } else {
                best = curr->R_tangent;
                curr = TREAP_RIGHT(curr, link);
            }
        } else {
            if (TREAP_LEFT(curr, link) && ccw(curr->L_tangent, curr, q) >= 0) {
                best = curr->L_tangent;
                curr = TREAP_LEFT(curr, link);
            } else if (TREAP_RIGHT(curr, link) && ccw(curr, curr->R_tangent, q) < 0) {
                best = curr->R_tangent;
                curr = TREAP_RIGHT(curr, link);
            } else {
                return curr;
            }
        }
    }
    return best;
}

static dyn_hull_node *tangent_from_left(dyn_hull_node *curr, dyn_hull_node *q)
{
    dyn_hull_node *best = curr;
    while (curr) {
        if (!TREAP_LEFT(curr, link) && !TREAP_RIGHT(curr, link))
            return curr;

        if (curr->is_swallowed) {
            if (ccw(curr->L_tangent, curr->R_tangent, q) >= 0) {
                best = curr->R_tangent;
                curr = TREAP_RIGHT(curr, link);
            } else {
                best = curr->L_tangent;
                curr = TREAP_LEFT(curr, link);
            }
        } else {
            if (TREAP_RIGHT(curr, link) && ccw(curr, curr->R_tangent, q) >= 0) {
                best = curr->R_tangent;
                curr = TREAP_RIGHT(curr, link);
            } else if (TREAP_LEFT(curr, link) && ccw(curr->L_tangent, curr, q) < 0) {
                best = curr->L_tangent;
                curr = TREAP_LEFT(curr, link);
            } else {
                return curr;
            }
        }
    }
    return best;
}

static dyn_hull_node *subtree_prev(dyn_hull_node *node, dyn_hull_node *root)
{
    if (TREAP_LEFT(node, link)) {
        node = TREAP_LEFT(node, link);
        while (TREAP_RIGHT(node, link))
            node = TREAP_RIGHT(node, link);
        return node;
    }
    while (node != root) {
        dyn_hull_node *p = TREAP_PARENT(node, link);
        if (node == TREAP_RIGHT(p, link))
            return p;
        node = p;
    }
    return NULL;
}

static dyn_hull_node *subtree_next(dyn_hull_node *node, dyn_hull_node *root)
{
    if (TREAP_RIGHT(node, link)) {
        node = TREAP_RIGHT(node, link);
        while (TREAP_LEFT(node, link))
            node = TREAP_LEFT(node, link);
        return node;
    }
    while (node != root) {
        dyn_hull_node *p = TREAP_PARENT(node, link);
        if (node == TREAP_LEFT(p, link))
            return p;
        node = p;
    }
    return NULL;
}

/* monotonic fallback bounds tangent search even if numeric comparisons stall */
static void find_common_tangent_monotonic(dyn_hull_node *L, dyn_hull_node *R, dyn_hull_node **out_l, dyn_hull_node **out_r)
{
    dyn_hull_node *ta = L->max_x_node;
    dyn_hull_node *tb = R->min_x_node;

    for (;;) {
        dyn_hull_node *best_l = ta;
        for (dyn_hull_node *p = subtree_prev(ta, L); p != NULL; p = subtree_prev(p, L)) {
            if (ccw(p, best_l, tb) >= 0)
                best_l = p;
        }
        dyn_hull_node *best_r = tb;
        for (dyn_hull_node *q = subtree_next(tb, R); q != NULL; q = subtree_next(q, R)) {
            if (ccw(best_l, best_r, q) >= 0)
                best_r = q;
        }
        if (best_l == ta && best_r == tb)
            break;
        ta = best_l;
        tb = best_r;
    }

    *out_l = ta;
    *out_r = tb;
}

static void get_common_tangent(dyn_hull_node *L, dyn_hull_node *R, dyn_hull_node **out_l, dyn_hull_node **out_r)
{
    dyn_hull_node *ta = L->max_x_node;
    dyn_hull_node *tb = R->min_x_node;

    size_t max_iters = L->size + R->size;
    int bridged = 0;
    for (size_t i = 0; i <= max_iters; i++) {
        dyn_hull_node *next_ta = tangent_from_right(L, tb);
        dyn_hull_node *next_tb = tangent_from_left(R, next_ta);
        if (next_ta == ta && next_tb == tb) {
            bridged = 1;
            break;
        }
        ta = next_ta;
        tb = next_tb;
    }

    if (!bridged) {
        find_common_tangent_monotonic(L, R, &ta, &tb);
    }

    *out_l = ta;
    *out_r = tb;
}

static void dyn_hull_augment(dyn_hull_node *node)
{
    node->min_x_node = node;
    node->size = 1;
    if (TREAP_LEFT(node, link)) {
        node->min_x_node = TREAP_LEFT(node, link)->min_x_node;
        node->size += TREAP_LEFT(node, link)->size;
    }

    node->max_x_node = node;
    if (TREAP_RIGHT(node, link)) {
        node->max_x_node = TREAP_RIGHT(node, link)->max_x_node;
        node->size += TREAP_RIGHT(node, link)->size;
    }

    if (!TREAP_LEFT(node, link) && !TREAP_RIGHT(node, link)) {
        node->is_swallowed = 0;
        node->L_tangent = node->R_tangent = NULL;
        return;
    }

    if (!TREAP_LEFT(node, link)) {
        node->is_swallowed = 0;
        node->L_tangent = NULL;
        node->R_tangent = tangent_from_left(TREAP_RIGHT(node, link), node);
        return;
    }

    if (!TREAP_RIGHT(node, link)) {
        node->is_swallowed = 0;
        node->L_tangent = tangent_from_right(TREAP_LEFT(node, link), node);
        node->R_tangent = NULL;
        return;
    }

    dyn_hull_node *ta, *tb;
    get_common_tangent(TREAP_LEFT(node, link), TREAP_RIGHT(node, link), &ta, &tb);

    if (ccw(ta, tb, node) <= 0) {
        node->is_swallowed = 1;
        node->L_tangent = ta;
        node->R_tangent = tb;
    } else {
        node->is_swallowed = 0;
        node->L_tangent = tangent_from_right(TREAP_LEFT(node, link), node);
        node->R_tangent = tangent_from_left(TREAP_RIGHT(node, link), node);
    }
}

#undef TREAP_AUGMENT
#define TREAP_AUGMENT(x) dyn_hull_augment(x)

TREAP_GENERATE_STATIC(dyn_hull_treap, dyn_hull_node, link, dyn_hull_cmp)

void dyn_hull_init(dyn_hull_tree *tree)
{
    if (!tree)
        return;
    TREAP_INIT(&tree->trt);
    uint64_t seed = 0x123456789ULL;
    tree->prng_state[0] = splitmix64(&seed);
    tree->prng_state[1] = splitmix64(&seed);
}

int dyn_hull_insert(dyn_hull_tree *tree, dyn_hull_node *p, double x, double y)
{
    if (!tree || !p || !isfinite(x) || !isfinite(y))
        return -1;

    dyn_hull_node search = {.x = x, .y = y};
    dyn_hull_node *existing = TREAP_FIND(dyn_hull_treap, &tree->trt, &search);
    if (existing) {
        if (y <= existing->y)
            return 1;
        TREAP_REMOVE(dyn_hull_treap, &tree->trt, existing);
    }

    p->x = x;
    p->y = y;
    TREAP_PRIO(p, link) = (uint32_t)next_xoroshiro(tree->prng_state);
    TREAP_INSERT(dyn_hull_treap, &tree->trt, p);
    return 0;
}

void dyn_hull_remove(dyn_hull_tree *tree, double x, double y)
{
    if (!tree || !isfinite(x) || !isfinite(y))
        return;
    dyn_hull_node search = {.x = x, .y = y};
    dyn_hull_node *res = TREAP_FIND(dyn_hull_treap, &tree->trt, &search);
    if (res && res->y == y) {
        TREAP_REMOVE(dyn_hull_treap, &tree->trt, res);
    }
}

static void collect_hull(dyn_hull_node *node, dyn_hull_node *min_node, dyn_hull_node *max_node, dyn_hull_cb cb, void *arg)
{
    if (!node)
        return;

    double min_x = min_node ? min_node->x : -INFINITY;
    double max_x = max_node ? max_node->x : INFINITY;

    if (node->L_tangent) {
        dyn_hull_node *actual_max = (max_node && max_node->x < node->L_tangent->x) ? max_node : node->L_tangent;
        if (min_x <= actual_max->x) {
            collect_hull(TREAP_LEFT(node, link), min_node, actual_max, cb, arg);
        }
    }

    if (!node->is_swallowed && node->x >= min_x && node->x <= max_x) {
        cb(node, arg);
    }

    if (node->R_tangent) {
        dyn_hull_node *actual_min = (min_node && min_node->x > node->R_tangent->x) ? min_node : node->R_tangent;
        if (actual_min->x <= max_x) {
            collect_hull(TREAP_RIGHT(node, link), actual_min, max_node, cb, arg);
        }
    }
}

/* only omit nonadjacent vertices of the completed boundary so both endpoints
 * of each shortcut are retained and tested against the final chord */
typedef struct hull_output {
    dyn_hull_node *first, *middle;
    dyn_hull_cb cb;
    void *arg;
} hull_output;

static void simplify_hull(dyn_hull_node *node, void *arg)
{
    hull_output *out = arg;
    if (!out->first) {
        out->first = node;
    } else if (!out->middle) {
        out->middle = node;
    } else {
        int turn = hull_orientation(out->first->x, out->first->y, out->middle->x, out->middle->y, node->x, node->y);
        out->cb(out->first, out->arg);
        if (turn == 0) {
            out->first = node;
            out->middle = NULL;
        } else {
            out->first = out->middle;
            out->middle = node;
        }
    }
}

void dyn_hull_foreach(dyn_hull_tree *tree, dyn_hull_cb cb, void *arg)
{
    if (!tree || !cb)
        return;
    dyn_hull_node *root = TREAP_ROOT(&tree->trt);
    if (root) {
        hull_output out = {.cb = cb, .arg = arg};
        collect_hull(root, NULL, NULL, simplify_hull, &out);
        if (out.first)
            cb(out.first, arg);
        if (out.middle)
            cb(out.middle, arg);
    }
}

static void print_hull_node(dyn_hull_node *node, void *arg)
{
    fprintf((FILE *)arg, "%.1f %.1f\n", node->x, node->y);
}

void dyn_hull_query(dyn_hull_tree *tree, FILE *stream)
{
    if (!tree || !stream)
        return;
    dyn_hull_foreach(tree, print_hull_node, stream);
}

void dyn_hull_destroy(dyn_hull_tree *tree)
{
    if (!tree)
        return;
    TREAP_INIT(&tree->trt);
}

static void graph_node(dyn_hull_node *node, FILE *f)
{
    fprintf(f, "  \"node%p\" [fillcolor=\"#1b4f72\", label=\"{{ (%.1f, %.1f) | prio: %" PRIu32 " } | { swallowed: %d }}\"];\n",
            (void *)node, node->x, node->y, TREAP_PRIO(node, link), node->is_swallowed);

    if (TREAP_LEFT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)TREAP_LEFT(node, link));
        graph_node(TREAP_LEFT(node, link), f);
    }
    if (TREAP_RIGHT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)TREAP_RIGHT(node, link));
        graph_node(TREAP_RIGHT(node, link), f);
    }
}

void dyn_hull_graph(dyn_hull_tree *tree, FILE *stream)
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

        if (TREAP_ROOT(&tree->trt)) {
            graph_node(TREAP_ROOT(&tree->trt), stream);
        }
        fprintf(stream, "}\n");
    }
}
