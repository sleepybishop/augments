# Augmented Search Trees

[![CI](https://github.com/sleepybishop/augments/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/sleepybishop/augments/actions/workflows/ci.yml)

Augmenting a small, dependable data structure to handle a more complex problem is a pattern I've used to great effect throughout my career. It feels like a relic from another time now that a package manager can pull libraries from every corner of the internet.

This repository is a modular C11 library of **12 augmented search trees** built on two intrusive macro templates:

1. **Red-black trees ([src/tree.h](src/tree.h))**: Adapted from OpenBSD's red-black tree macro library, with augmentation hooks maintained across updates and rotations.
2. **Treaps ([src/treap.h](src/treap.h))**: A BSD-style randomized binary search tree template supporting split and merge.

Red-black trees guarantee $O(\log n)$ height in the worst case, while treaps achieve $O(\log n)$ height in expectation. Actual query and update bounds vary by module: range-reporting queries are output-sensitive, incremental-hull updates are amortized, and dynamic-hull bridge computation can be linear in the subtree size in the worst case.

---

## Modules

### Red-Black Tree Augmentations (`src/tree.h`)

- **[Interval Tree](src/interval_tree.h)**: Tracks the maximum high endpoint (`max`) in each subtree for interval overlap and containment queries.
- **[Order-Statistic Tree](src/order_statistic.h)**: Tracks subtree node counts (`size`) for rank and order-selection queries.
- **[Range Sum Tree](src/range_sum.h)**: Tracks subtree value totals (`sum`) for dynamic range-sum queries and point updates.
- **[Range Minimum Tree](src/range_min.h)**: Tracks subtree minimums (`min_val`) for dynamic range minimum queries (RMQ) and point updates.
- **[Priority Search Tree](src/priority_search.h)**: Stores 2D points `(x, y)` ordered by `x` and tracks each subtree's maximum `y` (`max_y`) for 3-sided range queries (`[x_min, x_max]` with `y >= y_min`).
- **[Max Subarray Sum Tree](src/max_subarray.h)**: Tracks each subtree's `sum`, `max_prefix`, `max_suffix`, and `max_sub` to answer dynamic range maximum subarray sum queries.
- **[Hash Tree](src/hash_tree.h)**: Maintains a rolling hash of the full in-order sequence of stored values.
- **[LCP Tree](src/lcp_tree.h)**: Tracks the longest common prefix length across all stored string keys.
- **[Incremental Convex Hull](src/incremental_hull.h)**: Maintains the upper boundary of a 2D convex hull under point insertions, retaining only the highest point for each `x`-coordinate.

### Treap Augmentations (`src/treap.h`)

- **[Rope](src/rope.h)**: Tracks subtree sizes (`size`) to represent mutable character sequences with split/merge-based positional indexing, insertion, and deletion.
- **[Euler Tour Tree](src/euler_tour.h)**: Represents dynamic forests as Euler tours over treaps, supporting edge insertion (link), deletion (cut), and connectivity queries.
- **[Dynamic Convex Hull](src/dynamic_hull.h)**: Maintains the upper boundary of a 2D convex hull under both insertions and deletions, retaining only the highest point for each `x`-coordinate.

---

## Build & Test

Build and run the C regression tests and the Valgrind-checked Perl test suite (requires `perl` and `valgrind`):

```bash
make check
```

Format the C sources and headers with `clang-format`:

```bash
make indent
```

Generate transparent PNG visualizations under `images/` for all 12 modules (requires Graphviz `dot`):

```bash
make images
```

## License

This library is licensed under the 2-clause BSD license. See [LICENSE](LICENSE) for details.
