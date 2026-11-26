#include "heap.h"
#include <stdint.h>
#include <string.h>

/* ========================================================================= *
 * PRIMITIVE BINARY HEAPS                                                    *
 * ========================================================================= */

#define HEAP_TYPE   HeapU32
#define ELEM_TYPE   uint32_t
#define HEAP_SUFFIX u32
#define KEY_OF(x)   (x)
#include "templates/heap_tpl.inc"

#define HEAP_TYPE   HeapI32
#define ELEM_TYPE   int32_t
#define HEAP_SUFFIX i32
#define KEY_OF(x)   (x)
#include "templates/heap_tpl.inc"

#define HEAP_TYPE   HeapF32
#define ELEM_TYPE   float
#define HEAP_SUFFIX f32
#define KEY_OF(x)   (x)
#include "templates/heap_tpl.inc"

#define HEAP_TYPE   HeapU64
#define ELEM_TYPE   uint64_t
#define HEAP_SUFFIX u64
#define KEY_OF(x)   (x)
#include "templates/heap_tpl.inc"

#define HEAP_TYPE   HeapI64
#define ELEM_TYPE   int64_t
#define HEAP_SUFFIX i64
#define KEY_OF(x)   (x)
#include "templates/heap_tpl.inc"

#define HEAP_TYPE   HeapF64
#define ELEM_TYPE   double
#define HEAP_SUFFIX f64
#define KEY_OF(x)   (x)
#include "templates/heap_tpl.inc"

/* ========================================================================= *
 * RECORD BINARY HEAPS                                                       *
 * ========================================================================= */

#define HEAP_TYPE   HeapRecU32
#define ELEM_TYPE   struct RecU32
#define HEAP_SUFFIX recu32
#define KEY_OF(x)   ((x).key)
#include "templates/heap_tpl.inc"

#define HEAP_TYPE   HeapRecI32
#define ELEM_TYPE   struct RecI32
#define HEAP_SUFFIX reci32
#define KEY_OF(x)   ((x).key)
#include "templates/heap_tpl.inc"

#define HEAP_TYPE   HeapRecF32
#define ELEM_TYPE   struct RecF32
#define HEAP_SUFFIX recf32
#define KEY_OF(x)   ((x).key)
#include "templates/heap_tpl.inc"

#define HEAP_TYPE   HeapRecU64
#define ELEM_TYPE   struct RecU64
#define HEAP_SUFFIX recu64
#define KEY_OF(x)   ((x).key)
#include "templates/heap_tpl.inc"

#define HEAP_TYPE   HeapRecI64
#define ELEM_TYPE   struct RecI64
#define HEAP_SUFFIX reci64
#define KEY_OF(x)   ((x).key)
#include "templates/heap_tpl.inc"

#define HEAP_TYPE   HeapRecF64
#define ELEM_TYPE   struct RecF64
#define HEAP_SUFFIX recf64
#define KEY_OF(x)   ((x).key)
#include "templates/heap_tpl.inc"
