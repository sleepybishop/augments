#include "incremental_hull.h"
#include "hull_orientation.h"
#include <stdlib.h>
#include <math.h>

int inc_hull_cmp(inc_hull_node *a, inc_hull_node *b)
{
    if (a->x < b->x)
        return -1;
    if (a->x > b->x)
        return 1;
    return 0;
}

#undef RB_AUGMENT
#define RB_AUGMENT(x)                                                                                                              \
    do {                                                                                                                           \
    } while (0)

RB_GENERATE(inc_hull_rb, inc_hull_node, link, inc_hull_cmp)

void inc_hull_init(inc_hull_tree *tree)
{
    if (tree)
        RB_INIT(&tree->rbt);
}

/* permanent removal requires a true left turn or exact collinearity */
static int ccw_ge_zero(inc_hull_node *a, inc_hull_node *b, inc_hull_node *c)
{
    return hull_orientation_strict(a->x, a->y, b->x, b->y, c->x, c->y) >= 0;
}

int inc_hull_insert(inc_hull_tree *tree, inc_hull_node *p, double x, double y)
{
    if (!tree || !p || !isfinite(x) || !isfinite(y))
        return -1;

    inc_hull_node search = {.x = x, .y = y};
    inc_hull_node *conflict = inc_hull_rb_RB_FIND(&tree->rbt, &search);
    if (conflict) {
        if (y <= conflict->y)
            return 1;
        inc_hull_rb_RB_REMOVE(&tree->rbt, conflict);
    }

    p->x = x;
    p->y = y;
    inc_hull_rb_RB_INSERT(&tree->rbt, p);

    inc_hull_node *L = RB_PREV(inc_hull_rb, &tree->rbt, p);
    inc_hull_node *R = RB_NEXT(inc_hull_rb, &tree->rbt, p);

    /* if p is on or below the segment L->R, remove p */
    if (L && R && ccw_ge_zero(L, p, R)) {
        inc_hull_rb_RB_REMOVE(&tree->rbt, p);
        return 1;
    }

    /* eliminate obsolete left neighbors */
    while ((L = RB_PREV(inc_hull_rb, &tree->rbt, p)) != NULL) {
        inc_hull_node *L2 = RB_PREV(inc_hull_rb, &tree->rbt, L);
        if (L2 && ccw_ge_zero(L2, L, p)) {
            inc_hull_rb_RB_REMOVE(&tree->rbt, L);
        } else {
            break;
        }
    }

    /* eliminate obsolete right neighbors */
    while ((R = RB_NEXT(inc_hull_rb, &tree->rbt, p)) != NULL) {
        inc_hull_node *R2 = RB_NEXT(inc_hull_rb, &tree->rbt, R);
        if (R2 && ccw_ge_zero(p, R, R2)) {
            inc_hull_rb_RB_REMOVE(&tree->rbt, R);
        } else {
            break;
        }
    }
    return 0;
}

void inc_hull_destroy(inc_hull_tree *tree)
{
    if (!tree)
        return;
    RB_INIT(&tree->rbt);
}

static void graph_node(inc_hull_node *node, FILE *f)
{
    fprintf(f, "  \"node%p\" [fillcolor=\"%s\", label=\"(%.1f, %.1f)\"];\n", (void *)node,
            RB_COLOR(node, link) == RB_BLACK ? "#000000" : "#aa0000", node->x, node->y);
    if (RB_LEFT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"L\"];\n", (void *)node, (void *)RB_LEFT(node, link));
        graph_node(RB_LEFT(node, link), f);
    }
    if (RB_RIGHT(node, link)) {
        fprintf(f, "  \"node%p\" -> \"node%p\" [label=\"R\"];\n", (void *)node, (void *)RB_RIGHT(node, link));
        graph_node(RB_RIGHT(node, link), f);
    }
}

void inc_hull_graph(inc_hull_tree *tree, FILE *stream)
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
