#include "dynamic_table.h"
#include "sort.h"

/* ========================================================================= *
 * RECORD DYNAMIC TABLES                                                     *
 * ========================================================================= */

#define DT_NAME           RecI32
#define ELEM_TYPE         struct RecI32
#define KEY_TYPE          int32_t
#define KEY_OF(x)         ((x).key)
#define INSERT_PARAM      const struct RecI32 *x
#define INSERT_NULL_CHECK if (!x) return;
#define INSERT_VAL        (*x)
#define SORT_FN           radix_sort_reci32
#include "templates/dynamic_table_tpl.inc"

#define DT_NAME           RecI64
#define ELEM_TYPE         struct RecI64
#define KEY_TYPE          int64_t
#define KEY_OF(x)         ((x).key)
#define INSERT_PARAM      const struct RecI64 *x
#define INSERT_NULL_CHECK if (!x) return;
#define INSERT_VAL        (*x)
#define SORT_FN           radix_sort_reci64
#include "templates/dynamic_table_tpl.inc"

#define DT_NAME           RecU32
#define ELEM_TYPE         struct RecU32
#define KEY_TYPE          uint32_t
#define KEY_OF(x)         ((x).key)
#define INSERT_PARAM      const struct RecU32 *x
#define INSERT_NULL_CHECK if (!x) return;
#define INSERT_VAL        (*x)
#define SORT_FN           radix_sort_recu32
#include "templates/dynamic_table_tpl.inc"

#define DT_NAME           RecU64
#define ELEM_TYPE         struct RecU64
#define KEY_TYPE          uint64_t
#define KEY_OF(x)         ((x).key)
#define INSERT_PARAM      const struct RecU64 *x
#define INSERT_NULL_CHECK if (!x) return;
#define INSERT_VAL        (*x)
#define SORT_FN           radix_sort_recu64
#include "templates/dynamic_table_tpl.inc"

#define DT_NAME           RecF32
#define ELEM_TYPE         struct RecF32
#define KEY_TYPE          float
#define KEY_OF(x)         ((x).key)
#define INSERT_PARAM      const struct RecF32 *x
#define INSERT_NULL_CHECK if (!x) return;
#define INSERT_VAL        (*x)
#define SORT_FN           radix_sort_recf32
#include "templates/dynamic_table_tpl.inc"

#define DT_NAME           RecF64
#define ELEM_TYPE         struct RecF64
#define KEY_TYPE          double
#define KEY_OF(x)         ((x).key)
#define INSERT_PARAM      const struct RecF64 *x
#define INSERT_NULL_CHECK if (!x) return;
#define INSERT_VAL        (*x)
#define SORT_FN           radix_sort_recf64
#include "templates/dynamic_table_tpl.inc"

/* ========================================================================= *
 * PRIMITIVE DYNAMIC TABLES                                                  *
 * ========================================================================= */

#define DT_NAME           I32
#define ELEM_TYPE         int32_t
#define KEY_TYPE          int32_t
#define KEY_OF(x)         (x)
#define INSERT_PARAM      int32_t x
#define INSERT_NULL_CHECK
#define INSERT_VAL        x
#define SORT_FN           radix_sort_int32
#include "templates/dynamic_table_tpl.inc"

#define DT_NAME           I64
#define ELEM_TYPE         int64_t
#define KEY_TYPE          int64_t
#define KEY_OF(x)         (x)
#define INSERT_PARAM      int64_t x
#define INSERT_NULL_CHECK
#define INSERT_VAL        x
#define SORT_FN           radix_sort_int64
#include "templates/dynamic_table_tpl.inc"

#define DT_NAME           U32
#define ELEM_TYPE         uint32_t
#define KEY_TYPE          uint32_t
#define KEY_OF(x)         (x)
#define INSERT_PARAM      uint32_t x
#define INSERT_NULL_CHECK
#define INSERT_VAL        x
#define SORT_FN           radix_sort_uint32
#include "templates/dynamic_table_tpl.inc"

#define DT_NAME           U64
#define ELEM_TYPE         uint64_t
#define KEY_TYPE          uint64_t
#define KEY_OF(x)         (x)
#define INSERT_PARAM      uint64_t x
#define INSERT_NULL_CHECK
#define INSERT_VAL        x
#define SORT_FN           radix_sort_uint64
#include "templates/dynamic_table_tpl.inc"

#define DT_NAME           F32
#define ELEM_TYPE         float
#define KEY_TYPE          float
#define KEY_OF(x)         (x)
#define INSERT_PARAM      float x
#define INSERT_NULL_CHECK
#define INSERT_VAL        x
#define SORT_FN           radix_sort_float
#include "templates/dynamic_table_tpl.inc"

#define DT_NAME           F64
#define ELEM_TYPE         double
#define KEY_TYPE          double
#define KEY_OF(x)         (x)
#define INSERT_PARAM      double x
#define INSERT_NULL_CHECK
#define INSERT_VAL        x
#define SORT_FN           radix_sort_double
#include "templates/dynamic_table_tpl.inc"
