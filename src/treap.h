#ifndef TREAP_H
#define TREAP_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define TREAP_HEAD(name, type)                                                                                                     \
    struct name {                                                                                                                  \
        struct type *trh_root;                                                                                                     \
    }

#define TREAP_INITIALIZER(root) {NULL}
#define TREAP_INIT(root)                                                                                                           \
    do {                                                                                                                           \
        (root)->trh_root = NULL;                                                                                                   \
    } while (0)

#define TREAP_ENTRY(type)                                                                                                          \
    struct {                                                                                                                       \
        struct type *tre_left;                                                                                                     \
        struct type *tre_right;                                                                                                    \
        struct type *tre_parent;                                                                                                   \
        uint32_t tre_priority;                                                                                                     \
    }

#define TREAP_LEFT(elm, field) (elm)->field.tre_left
#define TREAP_RIGHT(elm, field) (elm)->field.tre_right
#define TREAP_PARENT(elm, field) (elm)->field.tre_parent
#define TREAP_PRIO(elm, field) (elm)->field.tre_priority
#define TREAP_ROOT(head) (head)->trh_root
#define TREAP_EMPTY(head) (TREAP_ROOT(head) == NULL)

#ifndef TREAP_AUGMENT
#define TREAP_AUGMENT(x)                                                                                                           \
    do {                                                                                                                           \
    } while (0)
#endif

#define TREAP_ROTATE_LEFT_RAW(head, elm, tmp, field)                                                                               \
    do {                                                                                                                           \
        (tmp) = TREAP_RIGHT(elm, field);                                                                                           \
        if ((TREAP_RIGHT(elm, field) = TREAP_LEFT(tmp, field)) != NULL) {                                                          \
            TREAP_PARENT(TREAP_LEFT(tmp, field), field) = (elm);                                                                   \
        }                                                                                                                          \
        if ((TREAP_PARENT(tmp, field) = TREAP_PARENT(elm, field)) != NULL) {                                                       \
            if ((elm) == TREAP_LEFT(TREAP_PARENT(elm, field), field))                                                              \
                TREAP_LEFT(TREAP_PARENT(elm, field), field) = (tmp);                                                               \
            else                                                                                                                   \
                TREAP_RIGHT(TREAP_PARENT(elm, field), field) = (tmp);                                                              \
        } else {                                                                                                                   \
            (head)->trh_root = (tmp);                                                                                              \
        }                                                                                                                          \
        TREAP_LEFT(tmp, field) = (elm);                                                                                            \
        TREAP_PARENT(elm, field) = (tmp);                                                                                          \
    } while (0)

#define TREAP_ROTATE_RIGHT_RAW(head, elm, tmp, field)                                                                              \
    do {                                                                                                                           \
        (tmp) = TREAP_LEFT(elm, field);                                                                                            \
        if ((TREAP_LEFT(elm, field) = TREAP_RIGHT(tmp, field)) != NULL) {                                                          \
            TREAP_PARENT(TREAP_RIGHT(tmp, field), field) = (elm);                                                                  \
        }                                                                                                                          \
        if ((TREAP_PARENT(tmp, field) = TREAP_PARENT(elm, field)) != NULL) {                                                       \
            if ((elm) == TREAP_LEFT(TREAP_PARENT(elm, field), field))                                                              \
                TREAP_LEFT(TREAP_PARENT(elm, field), field) = (tmp);                                                               \
            else                                                                                                                   \
                TREAP_RIGHT(TREAP_PARENT(elm, field), field) = (tmp);                                                              \
        } else {                                                                                                                   \
            (head)->trh_root = (tmp);                                                                                              \
        }                                                                                                                          \
        TREAP_RIGHT(tmp, field) = (elm);                                                                                           \
        TREAP_PARENT(elm, field) = (tmp);                                                                                          \
    } while (0)

#define TREAP_ROTATE_LEFT(head, elm, tmp, field)                                                                                   \
    do {                                                                                                                           \
        TREAP_ROTATE_LEFT_RAW(head, elm, tmp, field);                                                                              \
        TREAP_AUGMENT(elm);                                                                                                        \
        TREAP_AUGMENT(tmp);                                                                                                        \
    } while (0)

#define TREAP_ROTATE_RIGHT(head, elm, tmp, field)                                                                                  \
    do {                                                                                                                           \
        TREAP_ROTATE_RIGHT_RAW(head, elm, tmp, field);                                                                             \
        TREAP_AUGMENT(elm);                                                                                                        \
        TREAP_AUGMENT(tmp);                                                                                                        \
    } while (0)

#if defined(__GNUC__) || defined(__clang__)
#define TREAP_UNUSED __attribute__((__unused__))
#else
#define TREAP_UNUSED
#endif

#define TREAP_PROTOTYPE(name, type, field, cmp) TREAP_PROTOTYPE_INTERNAL(name, type, field, cmp, )
#define TREAP_PROTOTYPE_STATIC(name, type, field, cmp) TREAP_PROTOTYPE_INTERNAL(name, type, field, cmp, TREAP_UNUSED static)
#define TREAP_PROTOTYPE_INTERNAL(name, type, field, cmp, attr)                                                                     \
    attr struct type *name##_TREAP_INSERT(struct name *, struct type *);                                                           \
    attr struct type *name##_TREAP_REMOVE(struct name *, struct type *);                                                           \
    attr struct type *name##_TREAP_FIND(struct name *, struct type *);

#define TREAP_GENERATE(name, type, field, cmp) TREAP_GENERATE_INTERNAL(name, type, field, cmp, )
#define TREAP_GENERATE_STATIC(name, type, field, cmp) TREAP_GENERATE_INTERNAL(name, type, field, cmp, TREAP_UNUSED static)
#define TREAP_GENERATE_INTERNAL(name, type, field, cmp, attr)                                                                      \
    attr struct type *name##_TREAP_INSERT(struct name *head, struct type *elm)                                                     \
    {                                                                                                                              \
        struct type *parent = NULL;                                                                                                \
        struct type *node = TREAP_ROOT(head);                                                                                      \
        int comp = 0;                                                                                                              \
        while (node != NULL) {                                                                                                     \
            parent = node;                                                                                                         \
            comp = (cmp)(elm, node);                                                                                               \
            if (comp < 0)                                                                                                          \
                node = TREAP_LEFT(node, field);                                                                                    \
            else if (comp > 0)                                                                                                     \
                node = TREAP_RIGHT(node, field);                                                                                   \
            else                                                                                                                   \
                return (node);                                                                                                     \
        }                                                                                                                          \
        TREAP_PARENT(elm, field) = parent;                                                                                         \
        TREAP_LEFT(elm, field) = TREAP_RIGHT(elm, field) = NULL;                                                                   \
        if (parent != NULL) {                                                                                                      \
            if (comp < 0)                                                                                                          \
                TREAP_LEFT(parent, field) = elm;                                                                                   \
            else                                                                                                                   \
                TREAP_RIGHT(parent, field) = elm;                                                                                  \
        } else {                                                                                                                   \
            TREAP_ROOT(head) = elm;                                                                                                \
        }                                                                                                                          \
        TREAP_AUGMENT(elm);                                                                                                        \
        node = elm;                                                                                                                \
        while (TREAP_PARENT(node, field) != NULL && TREAP_PRIO(node, field) > TREAP_PRIO(TREAP_PARENT(node, field), field)) {      \
            struct type *p = TREAP_PARENT(node, field);                                                                            \
            struct type *tmp;                                                                                                      \
            if (node == TREAP_LEFT(p, field)) {                                                                                    \
                TREAP_ROTATE_RIGHT(head, p, tmp, field);                                                                           \
            } else {                                                                                                               \
                TREAP_ROTATE_LEFT(head, p, tmp, field);                                                                            \
            }                                                                                                                      \
        }                                                                                                                          \
        for (node = TREAP_PARENT(elm, field); node != NULL; node = TREAP_PARENT(node, field)) {                                    \
            TREAP_AUGMENT(node);                                                                                                   \
        }                                                                                                                          \
        return (NULL);                                                                                                             \
    }                                                                                                                              \
    attr struct type *name##_TREAP_REMOVE(struct name *head, struct type *elm)                                                     \
    {                                                                                                                              \
        struct type *tmp;                                                                                                          \
        while (TREAP_LEFT(elm, field) != NULL || TREAP_RIGHT(elm, field) != NULL) {                                                \
            if (TREAP_LEFT(elm, field) == NULL) {                                                                                  \
                TREAP_ROTATE_LEFT_RAW(head, elm, tmp, field);                                                                      \
            } else if (TREAP_RIGHT(elm, field) == NULL) {                                                                          \
                TREAP_ROTATE_RIGHT_RAW(head, elm, tmp, field);                                                                     \
            } else if (TREAP_PRIO(TREAP_LEFT(elm, field), field) > TREAP_PRIO(TREAP_RIGHT(elm, field), field)) {                   \
                TREAP_ROTATE_RIGHT_RAW(head, elm, tmp, field);                                                                     \
            } else {                                                                                                               \
                TREAP_ROTATE_LEFT_RAW(head, elm, tmp, field);                                                                      \
            }                                                                                                                      \
        }                                                                                                                          \
        struct type *parent = TREAP_PARENT(elm, field);                                                                            \
        if (parent != NULL) {                                                                                                      \
            if (TREAP_LEFT(parent, field) == elm)                                                                                  \
                TREAP_LEFT(parent, field) = NULL;                                                                                  \
            else                                                                                                                   \
                TREAP_RIGHT(parent, field) = NULL;                                                                                 \
        } else {                                                                                                                   \
            TREAP_ROOT(head) = NULL;                                                                                               \
        }                                                                                                                          \
        for (struct type *node = parent; node != NULL; node = TREAP_PARENT(node, field)) {                                         \
            TREAP_AUGMENT(node);                                                                                                   \
        }                                                                                                                          \
        return (elm);                                                                                                              \
    }                                                                                                                              \
    attr struct type *name##_TREAP_FIND(struct name *head, struct type *elm)                                                       \
    {                                                                                                                              \
        struct type *node = TREAP_ROOT(head);                                                                                      \
        int comp;                                                                                                                  \
        while (node != NULL) {                                                                                                     \
            comp = (cmp)(elm, node);                                                                                               \
            if (comp < 0)                                                                                                          \
                node = TREAP_LEFT(node, field);                                                                                    \
            else if (comp > 0)                                                                                                     \
                node = TREAP_RIGHT(node, field);                                                                                   \
            else                                                                                                                   \
                return (node);                                                                                                     \
        }                                                                                                                          \
        return (NULL);                                                                                                             \
    }

#define TREAP_GENERATE_IMPLICIT(name, type, field, size_field)                                                                     \
    static inline void name##_augment(struct type *node)                                                                           \
    {                                                                                                                              \
        if (!node)                                                                                                                 \
            return;                                                                                                                \
        node->size_field = 1;                                                                                                      \
        if (TREAP_LEFT(node, field))                                                                                               \
            node->size_field += TREAP_LEFT(node, field)->size_field;                                                               \
        if (TREAP_RIGHT(node, field))                                                                                              \
            node->size_field += TREAP_RIGHT(node, field)->size_field;                                                              \
    }                                                                                                                              \
    static inline struct type *name##_merge(struct type *l, struct type *r)                                                        \
    {                                                                                                                              \
        if (!l)                                                                                                                    \
            return r;                                                                                                              \
        if (!r)                                                                                                                    \
            return l;                                                                                                              \
        if (TREAP_PRIO(l, field) > TREAP_PRIO(r, field)) {                                                                         \
            struct type *merged_right = name##_merge(TREAP_RIGHT(l, field), r);                                                    \
            TREAP_RIGHT(l, field) = merged_right;                                                                                  \
            if (merged_right)                                                                                                      \
                TREAP_PARENT(merged_right, field) = l;                                                                             \
            name##_augment(l);                                                                                                     \
            return l;                                                                                                              \
        } else {                                                                                                                   \
            struct type *merged_left = name##_merge(l, TREAP_LEFT(r, field));                                                      \
            TREAP_LEFT(r, field) = merged_left;                                                                                    \
            if (merged_left)                                                                                                       \
                TREAP_PARENT(merged_left, field) = r;                                                                              \
            name##_augment(r);                                                                                                     \
            return r;                                                                                                              \
        }                                                                                                                          \
    }                                                                                                                              \
    static inline void name##_split(struct type *node, size_t k, struct type **l, struct type **r)                                 \
    {                                                                                                                              \
        if (!node) {                                                                                                               \
            *l = *r = NULL;                                                                                                        \
            return;                                                                                                                \
        }                                                                                                                          \
        size_t left_sz = TREAP_LEFT(node, field) ? TREAP_LEFT(node, field)->size_field : 0;                                        \
        if (left_sz >= k) {                                                                                                        \
            name##_split(TREAP_LEFT(node, field), k, l, &TREAP_LEFT(node, field));                                                 \
            if (TREAP_LEFT(node, field))                                                                                           \
                TREAP_PARENT(TREAP_LEFT(node, field), field) = node;                                                               \
            name##_augment(node);                                                                                                  \
            *r = node;                                                                                                             \
            TREAP_PARENT(*r, field) = NULL;                                                                                        \
        } else {                                                                                                                   \
            name##_split(TREAP_RIGHT(node, field), k - left_sz - 1, &TREAP_RIGHT(node, field), r);                                 \
            if (TREAP_RIGHT(node, field))                                                                                          \
                TREAP_PARENT(TREAP_RIGHT(node, field), field) = node;                                                              \
            name##_augment(node);                                                                                                  \
            *l = node;                                                                                                             \
            TREAP_PARENT(*l, field) = NULL;                                                                                        \
        }                                                                                                                          \
    }

#define TREAP_INSERT(name, x, y) name##_TREAP_INSERT(x, y)
#define TREAP_REMOVE(name, x, y) name##_TREAP_REMOVE(x, y)
#define TREAP_FIND(name, x, y) name##_TREAP_FIND(x, y)

#endif
