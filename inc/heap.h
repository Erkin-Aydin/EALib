#ifndef HEAP_H
#define HEAP_H

#include "ealib_macros.h"
#include "record.h"
#include <stddef.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================= *
 * BINARY HEAP DECLARATIONS (CLRS Ch. 6: A.heap_size, A.length)              *
 * ========================================================================= */

#define EALIB_DECL_HEAP(StructName, ElemType, Suffix) \
    typedef struct { \
        ElemType* data; \
        size_t heap_size; \
        size_t length; \
        int is_min_heap; \
    } StructName; \
    StructName* EALIB_CAT(heap_init_, Suffix)(size_t initial_length, int is_min_heap); \
    StructName* EALIB_CAT(build_heap_, Suffix)(const ElemType* arr, size_t n, int is_min_heap); \
    void        EALIB_CAT(heap_free_, Suffix)(StructName* A); \
    void        EALIB_CAT(heapify_, Suffix)(StructName* A, size_t i); \
    int         EALIB_CAT(heap_insert_, Suffix)(StructName* A, ElemType key); \
    int         EALIB_CAT(heap_extract_, Suffix)(StructName* A, ElemType* out); \
    int         EALIB_CAT(heap_minimum_, Suffix)(const StructName* A, ElemType* out); \
    int         EALIB_CAT(heap_maximum_, Suffix)(const StructName* A, ElemType* out)

/* Primitives */
EALIB_DECL_HEAP(HeapU32, uint32_t, u32);
EALIB_DECL_HEAP(HeapI32, int32_t,  i32);
EALIB_DECL_HEAP(HeapF32, float,    f32);
EALIB_DECL_HEAP(HeapU64, uint64_t, u64);
EALIB_DECL_HEAP(HeapI64, int64_t,  i64);
EALIB_DECL_HEAP(HeapF64, double,   f64);

/* Records */
EALIB_DECL_HEAP(HeapRecU32, struct RecU32, recu32);
EALIB_DECL_HEAP(HeapRecI32, struct RecI32, reci32);
EALIB_DECL_HEAP(HeapRecF32, struct RecF32, recf32);
EALIB_DECL_HEAP(HeapRecU64, struct RecU64, recu64);
EALIB_DECL_HEAP(HeapRecI64, struct RecI64, reci64);
EALIB_DECL_HEAP(HeapRecF64, struct RecF64, recf64);

#undef EALIB_DECL_HEAP

#ifdef __cplusplus
}
#endif

/* ========================================================================= *
 * C11 _Generic DISPATCH (CLRS Heap Calls)                                   *
 * ========================================================================= */

#if !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L

#define EALIB_HEAP_DISPATCH(A, op) _Generic((A), \
    HeapU32*:    EALIB_CAT(op, u32),    \
    HeapI32*:    EALIB_CAT(op, i32),    \
    HeapF32*:    EALIB_CAT(op, f32),    \
    HeapU64*:    EALIB_CAT(op, u64),    \
    HeapI64*:    EALIB_CAT(op, i64),    \
    HeapF64*:    EALIB_CAT(op, f64),    \
    HeapRecU32*: EALIB_CAT(op, recu32), \
    HeapRecI32*: EALIB_CAT(op, reci32), \
    HeapRecF32*: EALIB_CAT(op, recf32), \
    HeapRecU64*: EALIB_CAT(op, recu64), \
    HeapRecI64*: EALIB_CAT(op, reci64), \
    HeapRecF64*: EALIB_CAT(op, recf64)  \
)

#define EALIB_HEAP_CONST_DISPATCH(A, op) _Generic((A), \
    HeapU32*:          EALIB_CAT(op, u32),    \
    const HeapU32*:    EALIB_CAT(op, u32),    \
    HeapI32*:          EALIB_CAT(op, i32),    \
    const HeapI32*:    EALIB_CAT(op, i32),    \
    HeapF32*:          EALIB_CAT(op, f32),    \
    const HeapF32*:    EALIB_CAT(op, f32),    \
    HeapU64*:          EALIB_CAT(op, u64),    \
    const HeapU64*:    EALIB_CAT(op, u64),    \
    HeapI64*:          EALIB_CAT(op, i64),    \
    const HeapI64*:    EALIB_CAT(op, i64),    \
    HeapF64*:          EALIB_CAT(op, f64),    \
    const HeapF64*:    EALIB_CAT(op, f64),    \
    HeapRecU32*:       EALIB_CAT(op, recu32), \
    const HeapRecU32*: EALIB_CAT(op, recu32), \
    HeapRecI32*:       EALIB_CAT(op, reci32), \
    const HeapRecI32*: EALIB_CAT(op, reci32), \
    HeapRecF32*:       EALIB_CAT(op, recf32), \
    const HeapRecF32*: EALIB_CAT(op, recf32), \
    HeapRecU64*:       EALIB_CAT(op, recu64), \
    const HeapRecU64*: EALIB_CAT(op, recu64), \
    HeapRecI64*:       EALIB_CAT(op, reci64), \
    const HeapRecI64*: EALIB_CAT(op, reci64), \
    HeapRecF64*:       EALIB_CAT(op, recf64), \
    const HeapRecF64*: EALIB_CAT(op, recf64)  \
)

#define ea_heap_free(A)            EALIB_HEAP_DISPATCH((A), heap_free_)(A)
#define ea_heapify(A, i)           EALIB_HEAP_DISPATCH((A), heapify_)((A), (i))
#define ea_heap_insert(A, key)     EALIB_HEAP_DISPATCH((A), heap_insert_)((A), (key))
#define ea_heap_extract(A, out)    EALIB_HEAP_DISPATCH((A), heap_extract_)((A), (out))
#define ea_heap_minimum(A, out)    EALIB_HEAP_CONST_DISPATCH((A), heap_minimum_)((A), (out))
#define ea_heap_maximum(A, out)    EALIB_HEAP_CONST_DISPATCH((A), heap_maximum_)((A), (out))

#define ea_build_heap(arr, n, is_min) _Generic((arr), \
    uint32_t*:             build_heap_u32,    \
    const uint32_t*:       build_heap_u32,    \
    int32_t*:              build_heap_i32,    \
    const int32_t*:        build_heap_i32,    \
    float*:                build_heap_f32,    \
    const float*:          build_heap_f32,    \
    uint64_t*:             build_heap_u64,    \
    const uint64_t*:       build_heap_u64,    \
    int64_t*:              build_heap_i64,    \
    const int64_t*:        build_heap_i64,    \
    double*:               build_heap_f64,    \
    const double*:         build_heap_f64,    \
    struct RecU32*:        build_heap_recu32, \
    const struct RecU32*:  build_heap_recu32, \
    struct RecI32*:        build_heap_reci32, \
    const struct RecI32*:  build_heap_reci32, \
    struct RecF32*:        build_heap_recf32, \
    const struct RecF32*:  build_heap_recf32, \
    struct RecU64*:        build_heap_recu64, \
    const struct RecU64*:  build_heap_recu64, \
    struct RecI64*:        build_heap_reci64, \
    const struct RecI64*:  build_heap_reci64, \
    struct RecF64*:        build_heap_recf64, \
    const struct RecF64*:  build_heap_recf64  \
)((arr), (n), (is_min))

#endif /* C11 _Generic */

#endif /* HEAP_H */
