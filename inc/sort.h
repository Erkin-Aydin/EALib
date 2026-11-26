#ifndef SORT_H
#define SORT_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ealib_macros.h"
#include "record.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================= *
 * SORTING SUITE DECLARATIONS (CLRS Ch. 2, 6, 7, 8)                          *
 * ========================================================================= */

#define EALIB_DECL_SORT(Suffix, ElemType) \
    void EALIB_CAT(insertion_sort_, Suffix)(ElemType* A, size_t n); \
    void EALIB_CAT(heapsort_, Suffix)(ElemType* A, size_t n); \
    void EALIB_CAT(introsort_, Suffix)(ElemType* A, size_t p, size_t r, int depth_limit); \
    void EALIB_CAT(quicksort_, Suffix)(ElemType* A, size_t n); \
    void EALIB_CAT(radix_sort_, Suffix)(ElemType* A, size_t n)

/* Primitives */
EALIB_DECL_SORT(uint32, uint32_t);
EALIB_DECL_SORT(int32,  int32_t);
EALIB_DECL_SORT(float,  float);
EALIB_DECL_SORT(uint64, uint64_t);
EALIB_DECL_SORT(int64,  int64_t);
EALIB_DECL_SORT(double, double);

/* Records */
EALIB_DECL_SORT(recu32, struct RecU32);
EALIB_DECL_SORT(reci32, struct RecI32);
EALIB_DECL_SORT(recf32, struct RecF32);
EALIB_DECL_SORT(recu64, struct RecU64);
EALIB_DECL_SORT(reci64, struct RecI64);
EALIB_DECL_SORT(recf64, struct RecF64);

#undef EALIB_DECL_SORT

#ifdef __cplusplus
}
#endif

/* ========================================================================= *
 * C11 _Generic DISPATCH (CLRS Sorting Calls)                                *
 * ========================================================================= */

#if !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L

#define EALIB_SORT_DISPATCH(A, op) _Generic((A), \
    uint32_t*:      EALIB_CAT(op, uint32), \
    int32_t*:       EALIB_CAT(op, int32),  \
    float*:         EALIB_CAT(op, float),  \
    uint64_t*:      EALIB_CAT(op, uint64), \
    int64_t*:       EALIB_CAT(op, int64),  \
    double*:        EALIB_CAT(op, double), \
    struct RecU32*: EALIB_CAT(op, recu32), \
    struct RecI32*: EALIB_CAT(op, reci32), \
    struct RecF32*: EALIB_CAT(op, recf32), \
    struct RecU64*: EALIB_CAT(op, recu64), \
    struct RecI64*: EALIB_CAT(op, reci64), \
    struct RecF64*: EALIB_CAT(op, recf64)  \
)

#define ea_insertion_sort(A, n) EALIB_SORT_DISPATCH((A), insertion_sort_)((A), (n))
#define ea_heapsort(A, n)       EALIB_SORT_DISPATCH((A), heapsort_)((A), (n))
#define ea_quicksort(A, n)      EALIB_SORT_DISPATCH((A), quicksort_)((A), (n))
#define ea_radix_sort(A, n)     EALIB_SORT_DISPATCH((A), radix_sort_)((A), (n))
#define ea_sort(A, n)           ea_radix_sort((A), (n))

#endif /* C11 _Generic */

#endif /* SORT_H */
