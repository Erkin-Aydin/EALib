#include "sort.h"
#include "heap.h"
#include <stdlib.h>
#include <string.h>

static inline int fast_log2(size_t n)
{
    if (n <= 1) return 0;
#if defined(__GNUC__) || defined(__clang__)
    return (int)(sizeof(unsigned long long) * 8 - 1) - __builtin_clzll((unsigned long long)n);
#else
    int depth = 0;
    while (n >>= 1) depth++;
    return depth;
#endif
}

/* Order-preserving key-to-unsigned mappings for LSD Radix Sort */
static inline uint32_t map_u32(uint32_t k) { return k; }
static inline uint64_t map_u64(uint64_t k) { return k; }
static inline uint32_t map_i32(int32_t k)  { return (uint32_t)k ^ 0x80000000U; }
static inline uint64_t map_i64(int64_t k)  { return (uint64_t)k ^ 0x8000000000000000ULL; }

static inline uint32_t map_f32(float k)
{
    uint32_t u;
    memcpy(&u, &k, sizeof(u));
    return u ^ ((-(u >> 31)) | 0x80000000U);
}

static inline uint64_t map_f64(double k)
{
    uint64_t u;
    memcpy(&u, &k, sizeof(u));
    return u ^ ((-(u >> 63)) | 0x8000000000000000ULL);
}

/* ========================================================================= *
 * PRIMITIVE SORTS                                                           *
 * ========================================================================= */

#define SORT_SUFFIX  uint32
#define ELEM_TYPE    uint32_t
#define HEAP_TYPE    HeapU32
#define HEAPIFY_FN   heapify_u32
#define KEY_OF(x)    (x)
#define RADIX_MAP(k) map_u32(k)
#define RADIX_PASSES 4
#include "templates/sort_tpl.inc"

#define SORT_SUFFIX  int32
#define ELEM_TYPE    int32_t
#define HEAP_TYPE    HeapI32
#define HEAPIFY_FN   heapify_i32
#define KEY_OF(x)    (x)
#define RADIX_MAP(k) map_i32(k)
#define RADIX_PASSES 4
#include "templates/sort_tpl.inc"

#define SORT_SUFFIX  float
#define ELEM_TYPE    float
#define HEAP_TYPE    HeapF32
#define HEAPIFY_FN   heapify_f32
#define KEY_OF(x)    (x)
#define RADIX_MAP(k) map_f32(k)
#define RADIX_PASSES 4
#include "templates/sort_tpl.inc"

#define SORT_SUFFIX  uint64
#define ELEM_TYPE    uint64_t
#define HEAP_TYPE    HeapU64
#define HEAPIFY_FN   heapify_u64
#define KEY_OF(x)    (x)
#define RADIX_MAP(k) map_u64(k)
#define RADIX_PASSES 8
#include "templates/sort_tpl.inc"

#define SORT_SUFFIX  int64
#define ELEM_TYPE    int64_t
#define HEAP_TYPE    HeapI64
#define HEAPIFY_FN   heapify_i64
#define KEY_OF(x)    (x)
#define RADIX_MAP(k) map_i64(k)
#define RADIX_PASSES 8
#include "templates/sort_tpl.inc"

#define SORT_SUFFIX  double
#define ELEM_TYPE    double
#define HEAP_TYPE    HeapF64
#define HEAPIFY_FN   heapify_f64
#define KEY_OF(x)    (x)
#define RADIX_MAP(k) map_f64(k)
#define RADIX_PASSES 8
#include "templates/sort_tpl.inc"

/* ========================================================================= *
 * RECORD SORTS                                                              *
 * ========================================================================= */

#define SORT_SUFFIX  recu32
#define ELEM_TYPE    struct RecU32
#define HEAP_TYPE    HeapRecU32
#define HEAPIFY_FN   heapify_recu32
#define KEY_OF(x)    ((x).key)
#define RADIX_MAP(k) map_u32(k)
#define RADIX_PASSES 4
#include "templates/sort_tpl.inc"

#define SORT_SUFFIX  reci32
#define ELEM_TYPE    struct RecI32
#define HEAP_TYPE    HeapRecI32
#define HEAPIFY_FN   heapify_reci32
#define KEY_OF(x)    ((x).key)
#define RADIX_MAP(k) map_i32(k)
#define RADIX_PASSES 4
#include "templates/sort_tpl.inc"

#define SORT_SUFFIX  recf32
#define ELEM_TYPE    struct RecF32
#define HEAP_TYPE    HeapRecF32
#define HEAPIFY_FN   heapify_recf32
#define KEY_OF(x)    ((x).key)
#define RADIX_MAP(k) map_f32(k)
#define RADIX_PASSES 4
#include "templates/sort_tpl.inc"

#define SORT_SUFFIX  recu64
#define ELEM_TYPE    struct RecU64
#define HEAP_TYPE    HeapRecU64
#define HEAPIFY_FN   heapify_recu64
#define KEY_OF(x)    ((x).key)
#define RADIX_MAP(k) map_u64(k)
#define RADIX_PASSES 8
#include "templates/sort_tpl.inc"

#define SORT_SUFFIX  reci64
#define ELEM_TYPE    struct RecI64
#define HEAP_TYPE    HeapRecI64
#define HEAPIFY_FN   heapify_reci64
#define KEY_OF(x)    ((x).key)
#define RADIX_MAP(k) map_i64(k)
#define RADIX_PASSES 8
#include "templates/sort_tpl.inc"

#define SORT_SUFFIX  recf64
#define ELEM_TYPE    struct RecF64
#define HEAP_TYPE    HeapRecF64
#define HEAPIFY_FN   heapify_recf64
#define KEY_OF(x)    ((x).key)
#define RADIX_MAP(k) map_f64(k)
#define RADIX_PASSES 8
#include "templates/sort_tpl.inc"
