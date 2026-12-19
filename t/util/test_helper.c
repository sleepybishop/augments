#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src/interval_tree.h"
#include "src/max_subarray.h"
#include "src/order_statistic.h"
#include "src/priority_search.h"
#include "src/range_min.h"
#include "src/range_sum.h"
#include "src/hash_tree.h"
#include "src/lcp_tree.h"
#include "src/rope.h"
#include "src/euler_tour.h"
#include "src/incremental_hull.h"
#include "src/dynamic_hull.h"

static int itree_print_cb(itree_node *node, void *arg)
{
    (void)arg;
    printf("%zu|%zu|%zu\n", node->id, node->low, node->high);
    return 0;
}

static void ps_print_cb(ps_node *node, void *arg)
{
    (void)arg;
    printf("%.2f|%.2f\n", node->x, node->y);
}

#define NODE_POOL_CAP 10000
#define ALLOC_NODE(buf, idx)                                                                                                       \
    ((idx) < NODE_POOL_CAP ? &(buf)[(idx)++] : (fprintf(stderr, "node pool exhausted: %s\n", #buf), exit(1), &(buf)[0]))

itree_node it_nodes_buf[NODE_POOL_CAP];
int it_nodes_idx = 0;
os_node os_nodes_buf[NODE_POOL_CAP];
int os_nodes_idx = 0;
sum_node sum_nodes_buf[NODE_POOL_CAP];
int sum_nodes_idx = 0;
min_node min_nodes_buf[NODE_POOL_CAP];
int min_nodes_idx = 0;
ps_node ps_nodes_buf[NODE_POOL_CAP];
int ps_nodes_idx = 0;
sub_node sub_nodes_buf[NODE_POOL_CAP];
int sub_nodes_idx = 0;
hash_tree_node ht_nodes_buf[NODE_POOL_CAP];
int ht_nodes_idx = 0;
lcp_node lcp_nodes_buf[NODE_POOL_CAP];
int lcp_nodes_idx = 0;
rope_node rope_nodes_buf[NODE_POOL_CAP];
int rope_nodes_idx = 0;
inc_hull_node inc_nodes_buf[NODE_POOL_CAP];
int inc_nodes_idx = 0;
dyn_hull_node dyn_nodes_buf[NODE_POOL_CAP];
int dyn_nodes_idx = 0;
ett_node ett_nodes_buf[NODE_POOL_CAP];
int ett_nodes_idx = 0;
edge_map_node edge_map_buf[NODE_POOL_CAP];
int edge_map_idx = 0;

int main(void)
{
    itree it;
    sub_tree subt;
    os_tree ost;
    ps_tree pst;
    min_tree mt;
    sum_tree st;
    hash_tree_tree ht;
    lcp_tree lcpt;
    rope tropt;
    euler_tour ett;
    inc_hull_tree iht;
    dyn_hull_tree dht;

    interval_tree_init(&it);
    sub_tree_init(&subt);
    os_tree_init(&ost);
    ps_tree_init(&pst);
    min_tree_init(&mt);
    sum_tree_init(&st);
    hash_tree_init(&ht);
    lcp_tree_init(&lcpt);
    rope_init(&tropt);
    static ett_node *ett_nodes[1000];
    for (int i = 0; i < 1000; i++)
        ett_nodes[i] = ALLOC_NODE(ett_nodes_buf, ett_nodes_idx);
    euler_tour_init(&ett, 1000, ett_nodes);
    inc_hull_init(&iht);
    dyn_hull_init(&dht);

    char *buf = NULL;
    size_t buf_size = 0;

    while (getline(&buf, &buf_size, stdin) >= 0) {
        /* Strip trailing newline/carriage returns */
        buf[strcspn(buf, "\r\n")] = '\0';
        if (strlen(buf) == 0)
            continue;

        /* 1. Interval Tree Commands */
        if (strncmp(buf, "ITREE ADD ", 10) == 0) {
            size_t id, low, high;
            if (sscanf(buf + 10, "%zu|%zu|%zu", &id, &low, &high) == 3) {
                interval_tree_add(&it, ALLOC_NODE(it_nodes_buf, it_nodes_idx), low, high, id);
            }
        } else if (strncmp(buf, "ITREE REMOVE ", 13) == 0) {
            size_t low, high, id;
            if (sscanf(buf + 13, "%zu|%zu|%zu", &low, &high, &id) == 3) {
                interval_tree_remove(&it, low, high, id);
            }
        } else if (strncmp(buf, "ITREE FIND ", 11) == 0) {
            size_t low, high;
            int overlaps;
            if (sscanf(buf + 11, "%zu|%zu|%d", &low, &high, &overlaps) == 3) {
                interval_tree_find(&it, low, high, overlaps, itree_print_cb, NULL);
            }
        }

        /* 2. Order-Statistic Tree Commands */
        else if (strncmp(buf, "OSTREE ADD ", 11) == 0) {
            int key;
            if (sscanf(buf + 11, "%d", &key) == 1) {
                os_tree_add(&ost, ALLOC_NODE(os_nodes_buf, os_nodes_idx), key);
            }
        } else if (strncmp(buf, "OSTREE REMOVE ", 14) == 0) {
            int key;
            if (sscanf(buf + 14, "%d", &key) == 1) {
                os_tree_remove(&ost, key);
            }
        } else if (strncmp(buf, "OSTREE SELECT ", 14) == 0) {
            size_t rank;
            if (sscanf(buf + 14, "%zu", &rank) == 1) {
                os_node *n = os_tree_select(&ost, rank);
                if (n) {
                    printf("%d\n", n->key);
                } else {
                    printf("NULL\n");
                }
            }
        } else if (strncmp(buf, "OSTREE RANK ", 12) == 0) {
            int key;
            if (sscanf(buf + 12, "%d", &key) == 1) {
                size_t r = os_tree_rank(&ost, key);
                if (r == (size_t)-1) {
                    printf("NOT_FOUND\n");
                } else {
                    printf("%zu\n", r);
                }
            }
        }

        /* 3. Range Sum Tree Commands */
        else if (strncmp(buf, "SUMTREE ADD ", 12) == 0) {
            int key;
            double val;
            if (sscanf(buf + 12, "%d|%lf", &key, &val) == 2) {
                sum_tree_add(&st, ALLOC_NODE(sum_nodes_buf, sum_nodes_idx), key, val);
            }
        } else if (strncmp(buf, "SUMTREE REMOVE ", 15) == 0) {
            int key;
            if (sscanf(buf + 15, "%d", &key) == 1) {
                sum_tree_remove(&st, key);
            }
        } else if (strncmp(buf, "SUMTREE UPDATE ", 15) == 0) {
            int key;
            double val;
            if (sscanf(buf + 15, "%d|%lf", &key, &val) == 2) {
                sum_tree_update(&st, key, val);
            }
        } else if (strncmp(buf, "SUMTREE QUERY ", 14) == 0) {
            int low, high;
            if (sscanf(buf + 14, "%d|%d", &low, &high) == 2) {
                printf("%.2f\n", sum_tree_query(&st, low, high));
            }
        }

        /* 4. Range Minimum Tree Commands */
        else if (strncmp(buf, "MINTREE ADD ", 12) == 0) {
            int key;
            double val;
            if (sscanf(buf + 12, "%d|%lf", &key, &val) == 2) {
                min_tree_add(&mt, ALLOC_NODE(min_nodes_buf, min_nodes_idx), key, val);
            }
        } else if (strncmp(buf, "MINTREE REMOVE ", 15) == 0) {
            int key;
            if (sscanf(buf + 15, "%d", &key) == 1) {
                min_tree_remove(&mt, key);
            }
        } else if (strncmp(buf, "MINTREE UPDATE ", 15) == 0) {
            int key;
            double val;
            if (sscanf(buf + 15, "%d|%lf", &key, &val) == 2) {
                min_tree_update(&mt, key, val);
            }
        } else if (strncmp(buf, "MINTREE QUERY ", 14) == 0) {
            int low, high;
            if (sscanf(buf + 14, "%d|%d", &low, &high) == 2) {
                double res = min_tree_query(&mt, low, high);
                if (isinf(res) && res > 0) {
                    printf("INFINITY\n");
                } else {
                    printf("%.2f\n", res);
                }
            }
        }

        /* 5. Priority Search Tree Commands */
        else if (strncmp(buf, "PSTREE ADD ", 11) == 0) {
            double x, y;
            if (sscanf(buf + 11, "%lf|%lf", &x, &y) == 2) {
                ps_tree_add(&pst, ALLOC_NODE(ps_nodes_buf, ps_nodes_idx), x, y);
            }
        } else if (strncmp(buf, "PSTREE REMOVE ", 14) == 0) {
            double x, y;
            if (sscanf(buf + 14, "%lf|%lf", &x, &y) == 2) {
                ps_tree_remove(&pst, x, y);
            }
        } else if (strncmp(buf, "PSTREE QUERY ", 13) == 0) {
            double x_min, x_max, y_min;
            if (sscanf(buf + 13, "%lf|%lf|%lf", &x_min, &x_max, &y_min) == 3) {
                ps_tree_query(&pst, x_min, x_max, y_min, ps_print_cb, NULL);
            }
        }

        /* 6. Max Subarray Sum Tree Commands */
        else if (strncmp(buf, "MAXSUB ADD ", 11) == 0) {
            int key;
            double val;
            if (sscanf(buf + 11, "%d|%lf", &key, &val) == 2) {
                sub_tree_add(&subt, ALLOC_NODE(sub_nodes_buf, sub_nodes_idx), key, val);
            }
        } else if (strncmp(buf, "MAXSUB REMOVE ", 14) == 0) {
            int key;
            if (sscanf(buf + 14, "%d", &key) == 1) {
                sub_tree_remove(&subt, key);
            }
        } else if (strncmp(buf, "MAXSUB UPDATE ", 14) == 0) {
            int key;
            double val;
            if (sscanf(buf + 14, "%d|%lf", &key, &val) == 2) {
                sub_tree_update(&subt, key, val);
            }
        } else if (strncmp(buf, "MAXSUB QUERY ", 13) == 0) {
            int low, high;
            if (sscanf(buf + 13, "%d|%d", &low, &high) == 2) {
                printf("%.2f\n", sub_tree_query(&subt, low, high));
            }
        }

        /* 7. hash_tree Commands */
        else if (strncmp(buf, "HASHTREE ADD ", 13) == 0) {
            size_t key;
            char val;
            if (sscanf(buf + 13, "%zu|%c", &key, &val) == 2) {
                hash_tree_insert(&ht, ALLOC_NODE(ht_nodes_buf, ht_nodes_idx), key, val);
            }
        } else if (strncmp(buf, "HASHTREE REMOVE ", 16) == 0) {
            size_t key;
            if (sscanf(buf + 16, "%zu", &key) == 1) {
                hash_tree_remove(&ht, key);
            }
        } else if (strcmp(buf, "HASHTREE HASH") == 0) {
            printf("%llu\n", (unsigned long long)hash_tree_hash(&ht));
        }

        /* 8. LCP Commands */
        else if (strncmp(buf, "LCP ADD ", 8) == 0) {
            lcp_node *node = ALLOC_NODE(lcp_nodes_buf, lcp_nodes_idx);
            char *key = strdup(buf + 8);
            if (!key) {
                perror("strdup");
                return 1;
            }
            if (lcp_tree_add(&lcpt, node, key) != 0) {
                free(key);
                lcp_nodes_idx--;
            }
        } else if (strncmp(buf, "LCP REMOVE ", 11) == 0) {
            lcp_tree_remove(&lcpt, buf + 11);
        } else if (strcmp(buf, "LCP QUERY") == 0) {
            printf("%zu\n", lcp_tree_query(&lcpt));
        }

        /* 9. True Rope Commands */
        else if (strncmp(buf, "ROPE ADD ", 9) == 0) {
            size_t idx;
            char val;
            if (sscanf(buf + 9, "%zu|%c", &idx, &val) == 2) {
                rope_insert(&tropt, ALLOC_NODE(rope_nodes_buf, rope_nodes_idx), idx, val);
            }
        } else if (strncmp(buf, "ROPE REMOVE ", 12) == 0) {
            size_t idx;
            if (sscanf(buf + 12, "%zu", &idx) == 1) {
                rope_remove(&tropt, idx);
            }
        } else if (strncmp(buf, "ROPE QUERY ", 11) == 0) {
            size_t idx;
            if (sscanf(buf + 11, "%zu", &idx) == 1) {
                char res = rope_query(&tropt, idx);
                if (res) {
                    printf("%c\n", res);
                } else {
                    printf("\n");
                }
            }
        }

        /* 10. Euler Tour Commands */
        else if (strncmp(buf, "EULER LINK ", 11) == 0) {
            int u, v;
            if (sscanf(buf + 11, "%d %d", &u, &v) == 2) {
                ett_node *uv = ALLOC_NODE(ett_nodes_buf, ett_nodes_idx);
                ett_node *vu = ALLOC_NODE(ett_nodes_buf, ett_nodes_idx);
                edge_map_node *uv_map = ALLOC_NODE(edge_map_buf, edge_map_idx);
                edge_map_node *vu_map = ALLOC_NODE(edge_map_buf, edge_map_idx);
                euler_tour_link(&ett, u, v, uv, vu, uv_map, vu_map);
            }
        } else if (strncmp(buf, "EULER CUT ", 10) == 0) {
            int u, v;
            if (sscanf(buf + 10, "%d %d", &u, &v) == 2) {
                euler_tour_cut(&ett, u, v);
            }
        } else if (strncmp(buf, "EULER CONNECTED ", 16) == 0) {
            int u, v;
            if (sscanf(buf + 16, "%d %d", &u, &v) == 2) {
                printf("%d\n", euler_tour_connected(&ett, u, v));
            }
        }

        /* 11. Incremental Hull Commands */
        else if (strncmp(buf, "INCHULL ADD ", 12) == 0) {
            double x, y;
            if (sscanf(buf + 12, "%lf %lf", &x, &y) == 2) {
                inc_hull_insert(&iht, ALLOC_NODE(inc_nodes_buf, inc_nodes_idx), x, y);
            }
        } else if (strcmp(buf, "INCHULL QUERY") == 0) {
            inc_hull_node *curr;
            RB_FOREACH(curr, inc_hull_rb, &iht.rbt)
            {
                printf("%.1f %.1f\n", curr->x, curr->y);
            }
        }

        /* 12. Dynamic Hull Commands */
        else if (strncmp(buf, "DYNHULL ADD ", 12) == 0) {
            double x, y;
            if (sscanf(buf + 12, "%lf %lf", &x, &y) == 2) {
                dyn_hull_insert(&dht, ALLOC_NODE(dyn_nodes_buf, dyn_nodes_idx), x, y);
            }
        } else if (strncmp(buf, "DYNHULL REMOVE ", 15) == 0) {
            double x, y;
            if (sscanf(buf + 15, "%lf %lf", &x, &y) == 2) {
                dyn_hull_remove(&dht, x, y);
            }
        } else if (strcmp(buf, "DYNHULL QUERY") == 0) {
            dyn_hull_query(&dht, stdout);
        }

        else if (strcmp(buf, "GRAPH") == 0 || strcmp(buf, "ITREE GRAPH") == 0) {
            interval_tree_graph(&it, NULL);
        } else if (strcmp(buf, "INCHULL GRAPH") == 0) {
            inc_hull_graph(&iht, NULL);
        } else if (strcmp(buf, "DYNHULL GRAPH") == 0) {
            dyn_hull_graph(&dht, NULL);
        } else if (strcmp(buf, "EULER GRAPH") == 0) {
            euler_tour_graph(&ett, NULL);
        } else if (strcmp(buf, "OSTREE GRAPH") == 0) {
            os_tree_graph(&ost, NULL);
        } else if (strcmp(buf, "SUMTREE GRAPH") == 0) {
            sum_tree_graph(&st, NULL);
        } else if (strcmp(buf, "MINTREE GRAPH") == 0) {
            min_tree_graph(&mt, NULL);
        } else if (strcmp(buf, "PSTREE GRAPH") == 0) {
            ps_tree_graph(&pst, NULL);
        } else if (strcmp(buf, "MAXSUB GRAPH") == 0) {
            sub_tree_graph(&subt, NULL);
        } else if (strcmp(buf, "HASHTREE GRAPH") == 0) {
            hash_tree_graph(&ht, NULL);
        } else if (strcmp(buf, "LCP GRAPH") == 0) {
            lcp_tree_graph(&lcpt, NULL);
        } else if (strcmp(buf, "ROPE GRAPH") == 0) {
            rope_graph(&tropt, NULL);
        } else if (strncmp(buf, "ECHO ", 5) == 0) {
            printf("%s\n", buf + 5);
        }
    }

    free(buf);
    interval_tree_destroy(&it);
    sub_tree_destroy(&subt);
    os_tree_destroy(&ost);
    ps_tree_destroy(&pst);
    min_tree_destroy(&mt);
    sum_tree_destroy(&st);
    hash_tree_destroy(&ht);
    lcp_tree_destroy(&lcpt);
    for (int i = 0; i < lcp_nodes_idx; i++)
        free(lcp_nodes_buf[i].str);
    rope_destroy(&tropt);
    euler_tour_destroy(&ett);
    inc_hull_destroy(&iht);
    dyn_hull_destroy(&dht);

    return 0;
}
