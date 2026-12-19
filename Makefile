OBJ=src/interval_tree.o \
    src/order_statistic.o \
    src/range_sum.o \
    src/range_min.o \
    src/priority_search.o \
    src/max_subarray.o src/hash_tree.o \
    src/lcp_tree.o \
    src/rope.o \
    src/euler_tour.o \
    src/incremental_hull.o \
    src/dynamic_hull.o

CFLAGS   = -O2 -g -std=c11 -Wall -Wextra -fPIC
CFLAGS  += -funroll-loops -ftree-vectorize
override CPPFLAGS += -I.
override LDLIBS += -lm

all: $(OBJ)

$(OBJ) t/api_regression.o t/hull_regression.o t/util/test_helper.o: $(wildcard src/*.h)

src/range_sum.o src/max_subarray.o t/api_regression.o: override CFLAGS += -frounding-math

t/util/test_helper: t/util/test_helper.o $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

check: t/api_regression t/hull_regression t/util/test_helper
	valgrind --leak-check=full --error-exitcode=1 ./t/api_regression
	valgrind --leak-check=full --error-exitcode=1 ./t/hull_regression
	prove -v t/

t/api_regression: t/api_regression.o $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

t/hull_regression: t/hull_regression.o src/incremental_hull.o src/dynamic_hull.o
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

images: t/util/test_helper
	mkdir -p images
	(echo "ITREE ADD 1|10|20"; echo "ITREE ADD 2|15|25"; echo "ITREE ADD 3|5|15"; echo "ITREE ADD 4|30|40"; echo "ITREE ADD 5|25|35"; echo "ITREE ADD 6|8|12"; echo "ITREE ADD 7|1|6"; echo "ITREE GRAPH") | ./t/util/test_helper | dot -Tpng -o images/interval_tree.png
	(echo "MAXSUB ADD 1|3.0"; echo "MAXSUB ADD 2|-2.0"; echo "MAXSUB ADD 3|5.0"; echo "MAXSUB ADD 4|-1.0"; echo "MAXSUB ADD 5|4.0"; echo "MAXSUB ADD 6|-3.0"; echo "MAXSUB ADD 7|2.0"; echo "MAXSUB GRAPH") | ./t/util/test_helper | dot -Tpng -o images/max_subarray.png
	(echo "OSTREE ADD 10"; echo "OSTREE ADD 20"; echo "OSTREE ADD 30"; echo "OSTREE ADD 40"; echo "OSTREE ADD 50"; echo "OSTREE ADD 60"; echo "OSTREE ADD 70"; echo "OSTREE GRAPH") | ./t/util/test_helper | dot -Tpng -o images/order_statistic.png
	(echo "PSTREE ADD 10|20"; echo "PSTREE ADD 15|25"; echo "PSTREE ADD 5|15"; echo "PSTREE ADD 25|30"; echo "PSTREE ADD 20|10"; echo "PSTREE ADD 8|12"; echo "PSTREE ADD 30|5"; echo "PSTREE GRAPH") | ./t/util/test_helper | dot -Tpng -o images/priority_search.png
	(echo "MINTREE ADD 1|10.0"; echo "MINTREE ADD 2|5.0"; echo "MINTREE ADD 3|15.0"; echo "MINTREE ADD 4|3.0"; echo "MINTREE ADD 5|8.0"; echo "MINTREE ADD 6|12.0"; echo "MINTREE ADD 7|1.0"; echo "MINTREE GRAPH") | ./t/util/test_helper | dot -Tpng -o images/range_min.png
	(echo "SUMTREE ADD 1|10.0"; echo "SUMTREE ADD 2|5.0"; echo "SUMTREE ADD 3|15.0"; echo "SUMTREE ADD 4|3.0"; echo "SUMTREE ADD 5|8.0"; echo "SUMTREE ADD 6|12.0"; echo "SUMTREE ADD 7|1.0"; echo "SUMTREE GRAPH") | ./t/util/test_helper | dot -Tpng -o images/range_sum.png
	(echo "HASHTREE ADD 1|a"; echo "HASHTREE ADD 2|b"; echo "HASHTREE ADD 3|c"; echo "HASHTREE ADD 4|d"; echo "HASHTREE ADD 5|e"; echo "HASHTREE ADD 6|f"; echo "HASHTREE ADD 7|g"; echo "HASHTREE GRAPH") | ./t/util/test_helper | dot -Tpng -o images/hash_tree.png
	(echo "LCP ADD apple"; echo "LCP ADD application"; echo "LCP ADD banana"; echo "LCP ADD band"; echo "LCP ADD bandit"; echo "LCP ADD cat"; echo "LCP ADD dog"; echo "LCP GRAPH") | ./t/util/test_helper | dot -Tpng -o images/lcp_tree.png
	(echo "ROPE ADD 0|a"; echo "ROPE ADD 1|b"; echo "ROPE ADD 2|c"; echo "ROPE ADD 3|d"; echo "ROPE ADD 4|e"; echo "ROPE ADD 5|f"; echo "ROPE ADD 6|g"; echo "ROPE GRAPH") | ./t/util/test_helper | dot -Tpng -o images/rope.png
	(echo "INCHULL ADD 10.0 0.0"; echo "INCHULL ADD 15.0 75.0"; echo "INCHULL ADD 18.0 96.0"; echo "INCHULL ADD 20.0 100.0"; echo "INCHULL ADD 22.0 96.0"; echo "INCHULL ADD 25.0 75.0"; echo "INCHULL ADD 30.0 0.0"; echo "INCHULL GRAPH") | ./t/util/test_helper | dot -Tpng -o images/incremental_hull.png
	(echo "DYNHULL ADD 10.0 0.0"; echo "DYNHULL ADD 15.0 75.0"; echo "DYNHULL ADD 18.0 96.0"; echo "DYNHULL ADD 20.0 100.0"; echo "DYNHULL ADD 22.0 96.0"; echo "DYNHULL ADD 25.0 75.0"; echo "DYNHULL ADD 30.0 0.0"; echo "DYNHULL GRAPH") | ./t/util/test_helper | dot -Tpng -o images/dynamic_hull.png
	(echo "EULER LINK 0 1"; echo "EULER LINK 1 2"; echo "EULER LINK 2 3"; echo "EULER LINK 3 4"; echo "EULER LINK 4 5"; echo "EULER LINK 5 6"; echo "EULER GRAPH") | ./t/util/test_helper | dot -Tpng -o images/euler_tour.png

clean:
	$(RM) src/*.o t/*.o t/util/*.o t/api_regression t/hull_regression t/util/test_helper

indent:
	find src t -name '*.[hc]' -print0 | xargs -0 clang-format -i

scan:
	scan-build --status-bugs $(MAKE) -B all

.PHONY: all check images clean indent scan
