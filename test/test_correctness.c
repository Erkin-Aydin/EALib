#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <limits.h>

#include "bitset.h"
#include "disjoint_set_forest.h"
#include "dynamic_table.h"
#include "heap.h"
#include "mm.h"
#include "mst.h"
#include "sort.h"

static void test_bitset_module(void)
{
    /* Universe size 0 edge case */
    struct bitset *empty = NULL;
    assert(bitset_init(&empty, 0) == BITSET_SUCCESS);
    assert(empty != NULL);
    int found = -1;
    assert(bitset_insert(empty, 0) == BITSET_BOUNDS_ERR);
    assert(bitset_search(empty, 0, &found) == BITSET_BOUNDS_ERR);
    size_t card = 99;
    assert(bitset_cardinality(empty, &card) == BITSET_SUCCESS);
    assert(card == 0);
    assert(bitset_clear(empty) == BITSET_SUCCESS);
    assert(bitset_free(&empty) == BITSET_SUCCESS);
    assert(empty == NULL);

    /* Standard CLRS Dynamic-Set operations + leak-free munmap */
    struct bitset *S1 = NULL, *S2 = NULL, *D = NULL;
    assert(bitset_init(&S1, 200) == BITSET_SUCCESS);
    assert(bitset_init(&S2, 200) == BITSET_SUCCESS);
    assert(bitset_init(&D, 200) == BITSET_SUCCESS);

    for (size_t i = 0; i < 200; i += 2) assert(bitset_insert(S1, i) == BITSET_SUCCESS);
    for (size_t i = 0; i < 200; i += 3) assert(bitset_insert(S2, i) == BITSET_SUCCESS);

    assert(bitset_insert(S1, 200) == BITSET_BOUNDS_ERR);
    assert(bitset_delete(S1, 2) == BITSET_SUCCESS);
    assert(bitset_search(S1, 2, &found) == BITSET_SUCCESS && found == 0);
    assert(bitset_search(S1, 4, &found) == BITSET_SUCCESS && found == 1);
    assert(bitset_insert(S1, 2) == BITSET_SUCCESS);

    assert(bitset_intersect(D, S1, S2) == BITSET_SUCCESS);
    assert(bitset_cardinality(D, &card) == BITSET_SUCCESS);
    assert(card == 34); /* multiples of 6 in [0, 199] */

    assert(bitset_union(D, S1, S2) == BITSET_SUCCESS);
    assert(bitset_cardinality(D, &card) == BITSET_SUCCESS);
    assert(card == 100 + 67 - 34);

    assert(bitset_difference(D, S1, S2) == BITSET_SUCCESS);
    assert(bitset_cardinality(D, &card) == BITSET_SUCCESS);
    assert(card == 100 - 34);

    assert(bitset_clear(S1) == BITSET_SUCCESS);
    assert(bitset_cardinality(S1, &card) == BITSET_SUCCESS && card == 0);

    assert(bitset_free(&S1) == BITSET_SUCCESS && S1 == NULL);
    assert(bitset_free(&S2) == BITSET_SUCCESS && S2 == NULL);
    assert(bitset_free(&D) == BITSET_SUCCESS && D == NULL);
    printf("[PASS] bitset (CLRS INSERT/DELETE/SEARCH/cardinality)\n");
}

static void test_heap_module(void)
{
    /* Primitive min-heap via C11 _Generic CLRS calls */
    HeapI32 *hmin = heap_init_i32(4, 1);
    assert(hmin != NULL);
    int32_t vals[] = { 42, -10, 7, 0, INT32_MAX, INT32_MIN, 7, -1 };
    size_t n = sizeof(vals) / sizeof(vals[0]);
    for (size_t i = 0; i < n; i++) assert(ea_heap_insert(hmin, vals[i]) == 1);

    /* HEAP-MAXIMUM must reject a min-heap; HEAP-MINIMUM must succeed */
    int32_t dummy = 0;
    assert(ea_heap_maximum(hmin, &dummy) == 0);

    int32_t prev = INT32_MIN, cur = 0;
    for (size_t i = 0; i < n; i++)
    {
        assert(ea_heap_minimum(hmin, &cur) == 1);
        int32_t ext = 0;
        assert(ea_heap_extract(hmin, &ext) == 1);
        assert(ext == cur);
        if (i > 0) assert(prev <= cur);
        prev = cur;
    }
    assert(ea_heap_extract(hmin, &cur) == 0);
    ea_heap_free(hmin);

    /* Max-heap via BUILD-HEAP (ea_build_heap) on records */
    struct RecF64 recs[] = {
        { -3.5, (void*)1 }, { 10.25, (void*)2 }, { 0.0, (void*)3 },
        { -100.0, (void*)4 }, { 10.25, (void*)5 }, { 1e-9, (void*)6 }
    };
    HeapRecF64 *hmax = ea_build_heap(recs, 6, 0);
    assert(hmax != NULL);
    struct RecF64 rdummy = { 0.0, NULL };
    assert(ea_heap_minimum(hmax, &rdummy) == 0);

    struct RecF64 rprev = { 1e30, NULL }, rcur;
    for (size_t i = 0; i < 6; i++)
    {
        struct RecF64 rmax = { 0.0, NULL };
        assert(ea_heap_maximum(hmax, &rmax) == 1);
        assert(ea_heap_extract(hmax, &rcur) == 1);
        assert(rcur.key == rmax.key);
        assert(rcur.key <= rprev.key);
        rprev = rcur;
    }
    ea_heap_free(hmax);
    printf("[PASS] heap (CLRS BUILD-HEAP/HEAPIFY/HEAP-MINIMUM/HEAP-MAXIMUM + _Generic)\n");
}

static void test_sort_module(void)
{
    int32_t empty[1] = { 0 };
    ea_radix_sort(empty, 0);
    ea_radix_sort(empty, 1);

    const size_t N = 2500;
    int32_t *i32 = (int32_t *)malloc(N * sizeof(int32_t));
    double *f64 = (double *)malloc(N * sizeof(double));
    struct RecF64 *rf64 = (struct RecF64 *)malloc(N * sizeof(struct RecF64));
    assert(i32 && f64 && rf64);

    uint32_t rng = 123456789U;
    for (size_t i = 0; i < N; i++)
    {
        rng = rng * 1664525U + 1013904223U;
        i32[i] = (int32_t)rng;
        f64[i] = ((double)(int32_t)rng) * 1e-4;
        rf64[i].key = ((double)((int32_t)(rng % 17) - 8)) * 0.5;
        rf64[i].data = (void*)(uintptr_t)i;
    }
    i32[0] = INT32_MIN;
    i32[1] = INT32_MAX;
    i32[2] = 0;
    f64[0] = -0.0;
    f64[1] = 0.0;
    f64[2] = -1e100;
    f64[3] = 1e100;

    ea_radix_sort(i32, N);
    ea_radix_sort(f64, N);
    ea_sort(rf64, N);
    for (size_t i = 1; i < N; i++)
    {
        assert(i32[i - 1] <= i32[i]);
        assert(f64[i - 1] <= f64[i]);
        assert(rf64[i - 1].key <= rf64[i].key);
        if (rf64[i - 1].key == rf64[i].key)
        {
            assert((uintptr_t)rf64[i - 1].data < (uintptr_t)rf64[i].data);
        }
    }

    uint64_t eq[200];
    for (size_t i = 0; i < 200; i++) eq[i] = 777ULL;
    ea_block_introsort(eq, 200);
    for (size_t i = 0; i < 200; i++) assert(eq[i] == 777ULL);

    uint64_t rev[200];
    for (size_t i = 0; i < 200; i++) rev[i] = 200 - i;
    ea_block_introsort(rev, 200);
    for (size_t i = 1; i < 200; i++) assert(rev[i - 1] <= rev[i]);

    for (size_t i = 0; i < 200; i++) rev[i] = 200 - i;
    ea_heapsort(rev, 200);
    for (size_t i = 1; i < 200; i++) assert(rev[i - 1] <= rev[i]);

    for (size_t i = 0; i < 50; i++) rev[i] = 50 - i;
    ea_insertion_sort(rev, 50);
    for (size_t i = 1; i < 50; i++) assert(rev[i - 1] <= rev[i]);

    free(i32);
    free(f64);
    free(rf64);
    printf("[PASS] sort (INSERTION-SORT/HEAPSORT/BLOCK-INTROSORT/RADIX-SORT + _Generic)\n");
}

static void test_dynamic_table_module(void)
{
    struct I32_dt *T = NULL;
    ea_table_init(&T);
    assert(T != NULL);

    for (int32_t i = 100; i >= -100; i--)
    {
        ea_table_insert(T, i * 3);
    }
    size_t pos = 0;
    assert(ea_table_linear_search(T, -30, &pos) == 1);
    assert(T->table[pos] == -30);
    assert(ea_table_binary_search(T, 99, &pos) == 1);
    assert(T->table[pos] == 99);
    assert(ea_table_binary_search(T, 98, &pos) == 0);

    int32_t popped = 0;
    while (T->num > 0) ea_table_delete(T, &popped);
    assert(T->size == BASE_DT_SIZE);
    ea_table_free(&T);
    assert(T == NULL);

    struct RecF64_dt *RT = NULL;
    ea_table_init(&RT);
    for (int i = 0; i < 50; i++)
    {
        struct RecF64 r = { (double)(50 - i) * 0.25, (void*)(uintptr_t)i };
        ea_table_insert(RT, &r);
    }
    assert(ea_table_binary_search(RT, 2.5, &pos) == 1);
    assert(RT->table[pos].key == 2.5);
    ea_table_free(&RT);
    assert(RT == NULL);
    printf("[PASS] dynamic_table (CLRS TABLE-INSERT/TABLE-DELETE/T.num/T.size + _Generic)\n");
}

static void test_dsf_and_mst_modules(void)
{
    /* Direct test of MAKE-SET / FIND-SET / UNION */
    DisjointSetForest *ds = dsf_init(5);
    assert(ds != NULL);
    assert(find_set(ds, 0) != find_set(ds, 1));
    assert(union_sets(ds, 0, 1) == 1);
    assert(union_sets(ds, 0, 1) == 0);
    assert(find_set(ds, 0) == find_set(ds, 1));
    make_set(ds, 0);
    assert(ds->p[0] == 0 && ds->rank[0] == 0);
    dsf_free(ds);

    /* MatrixMarket scientific notation + negative-weight MST cross-check */
    const char *tmp_path = "/tmp/ealib_test_sci_neg.mtx";
    FILE *f = fopen(tmp_path, "w");
    assert(f != NULL);
    fprintf(f, "%%%%MatrixMarket matrix coordinate real symmetric\n");
    fprintf(f, "%% test graph with negative weights and scientific notation\n");
    fprintf(f, "5 5 7\n");
    fprintf(f, "1 2 -1.0\n");
    fprintf(f, "1 3 2.5e-1\n");
    fprintf(f, "2 3 1.5e+1\n");
    fprintf(f, "2 4 -2.5e0\n");
    fprintf(f, "3 4 3.0\n");
    fprintf(f, "3 5 4.0e-2\n");
    fprintf(f, "4 5 1.0e1\n");
    fclose(f);

    struct mmdata mm_seq, mm_omp;
    assert(initialize_mm(tmp_path, &mm_seq) == 0);
    assert(initialize_mm_omp(tmp_path, &mm_omp) == 0);

    assert(mm_seq.N == mm_omp.N && mm_seq.M == mm_omp.M && mm_seq.NNZ == mm_omp.NNZ);
    assert(mm_seq.symmetricity == 1 && mm_omp.symmetricity == 1);
    assert(mm_seq.binary == 0 && mm_omp.binary == 0);
    for (long int i = 0; i < mm_seq.NNZ; i++)
    {
        assert(mm_seq.x[i] == mm_omp.x[i]);
        assert(mm_seq.y[i] == mm_omp.y[i]);
        assert(fabs(mm_seq.v[i] - mm_omp.v[i]) < 1e-12);
    }

    struct csrdata csr;
    convert_to_csr(&mm_omp, &csr);
    freemm(&mm_seq);
    freemm(&mm_omp);

    double expected = -3.21;
    double wk = mst_kruskal(&csr, NULL);
    double wp = mst_prim(&csr, NULL);
    double ws = mst_sollin(&csr, NULL);
    double wo = mst_sollin_omp(&csr, 4, NULL);

    assert(fabs(wk - expected) < 1e-9);
    assert(fabs(wp - expected) < 1e-9);
    assert(fabs(ws - expected) < 1e-9);
    assert(fabs(wo - expected) < 1e-9);

    free(csr.xadj);
    free(csr.adj);
    free(csr.values);

    int xadj1[2] = { 0, 0 };
    struct csrdata csr1 = { 1, xadj1, NULL, NULL };
    assert(mst_kruskal(&csr1, NULL) == 0.0);
    assert(mst_prim(&csr1, NULL) == 0.0);
    assert(mst_sollin(&csr1, NULL) == 0.0);
    assert(mst_sollin_omp(&csr1, 2, NULL) == 0.0);

    remove(tmp_path);
    printf("[PASS] dsf (CLRS MAKE-SET/FIND-SET/UNION), mm, & mst\n");
}

int main(void)
{
    test_bitset_module();
    test_heap_module();
    test_sort_module();
    test_dynamic_table_module();
    test_dsf_and_mst_modules();
    printf("All EALib CLRS correctness tests passed!\n");
    return 0;
}
