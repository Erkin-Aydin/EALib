#include "disjoint_set_forest.h"

/* CLRS Ch. 21.3: MAKE-SET(x) */
void make_set(DisjointSetForest* ds, size_t x)
{
    ds->p[x] = x;
    ds->rank[x] = 0;
}

DisjointSetForest* dsf_init(size_t n)
{
    DisjointSetForest* ds = (DisjointSetForest*)malloc(sizeof(DisjointSetForest));
    if (!ds) return NULL;

    ds->p = (size_t*)malloc(n * sizeof(size_t));
    ds->rank = (size_t*)malloc(n * sizeof(size_t));

    if (n > 0 && (!ds->p || !ds->rank))
    {
        free(ds->p);
        free(ds->rank);
        free(ds);
        return NULL;
    }

    ds->size = n;

    for (size_t x = 0; x < n; x++)
    {
        make_set(ds, x);
    }

    return ds;
}

void dsf_free(DisjointSetForest* ds)
{
    if (ds)
    {
        free(ds->p);
        free(ds->rank);
        free(ds);
    }
}

/* CLRS Ch. 21.3: FIND-SET(x) with two-pass path compression */
size_t find_set(DisjointSetForest* ds, size_t x)
{
    size_t root = x;
    while (ds->p[root] != root)
    {
        root = ds->p[root];
    }

    while (ds->p[x] != root)
    {
        size_t next = ds->p[x];
        ds->p[x] = root;
        x = next;
    }

    return root;
}

/* CLRS Ch. 21.3: LINK(x, y) — union by rank */
static void link_sets(DisjointSetForest* ds, size_t x, size_t y)
{
    if (ds->rank[x] > ds->rank[y])
    {
        ds->p[y] = x;
    }
    else
    {
        ds->p[x] = y;
        if (ds->rank[x] == ds->rank[y])
        {
            ds->rank[y]++;
        }
    }
}

/* CLRS Ch. 21.3: UNION(x, y) */
int union_sets(DisjointSetForest* ds, size_t x, size_t y)
{
    size_t rx = find_set(ds, x);
    size_t ry = find_set(ds, y);
    if (rx == ry)
    {
        return 0;
    }
    link_sets(ds, rx, ry);
    return 1;
}
