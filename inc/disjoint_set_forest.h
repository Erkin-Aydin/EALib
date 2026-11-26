#ifndef DISJOINT_SET_FOREST_H
#define DISJOINT_SET_FOREST_H

#include <stddef.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================= *
 * DISJOINT-SET FOREST (CLRS Ch. 21.3: p[] parent, rank[] upper-bound height)*
 * ========================================================================= */

typedef struct
{
    size_t* p;
    size_t* rank;
    size_t size;
} DisjointSetForest;

/* ========================================================================= *
 * CLRS DISJOINT-SET OPERATIONS                                              *
 * ========================================================================= */

/* Allocates a forest of n elements and invokes MAKE-SET(x) for x in [0, n) */
DisjointSetForest* dsf_init(size_t n);
void dsf_free(DisjointSetForest* ds);

/* MAKE-SET(x): creates a singleton set {x} with x.p = x and x.rank = 0 */
void make_set(DisjointSetForest* ds, size_t x);

/* FIND-SET(x): returns representative of x's set (with path compression) */
size_t find_set(DisjointSetForest* ds, size_t x);

/* UNION(x, y): unites sets containing x and y via LINK (union by rank).
 * Returns 1 if a merge occurred, 0 if x and y were already in the same set.
 */
int union_sets(DisjointSetForest* ds, size_t x, size_t y);

#ifdef __cplusplus
}
#endif

#endif /* DISJOINT_SET_FOREST_H */
