#ifndef _DYNAMIC_TABLE_H_
#define _DYNAMIC_TABLE_H_

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ealib_macros.h"
#include "record.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BASE_DT_SIZE 8

/* ========================================================================= *
 * DYNAMIC TABLE DECLARATIONS (CLRS Ch. 17.4: T.table, T.num, T.size)        *
 * ========================================================================= */

#define EALIB_DECL_DT(Name, ElemType, KeyType, InsertParam) \
    struct EALIB_CAT(Name, _dt) { \
        size_t size; \
        size_t num; \
        int is_sorted; \
        ElemType *table; \
    }; \
    void EALIB_CAT(table_init_, Name)(struct EALIB_CAT(Name, _dt) **T); \
    void EALIB_CAT(table_insert_, Name)(struct EALIB_CAT(Name, _dt) *T, InsertParam); \
    void EALIB_CAT(table_delete_, Name)(struct EALIB_CAT(Name, _dt) *T, ElemType *deleted_data); \
    int  EALIB_CAT(table_linear_search_, Name)(struct EALIB_CAT(Name, _dt) *T, KeyType key, size_t *position); \
    int  EALIB_CAT(table_binary_search_, Name)(struct EALIB_CAT(Name, _dt) *T, KeyType key, size_t *position); \
    void EALIB_CAT(table_free_, Name)(struct EALIB_CAT(Name, _dt) **T)

/* Records */
EALIB_DECL_DT(RecI32, struct RecI32, int32_t,  const struct RecI32 *x);
EALIB_DECL_DT(RecI64, struct RecI64, int64_t,  const struct RecI64 *x);
EALIB_DECL_DT(RecU32, struct RecU32, uint32_t, const struct RecU32 *x);
EALIB_DECL_DT(RecU64, struct RecU64, uint64_t, const struct RecU64 *x);
EALIB_DECL_DT(RecF32, struct RecF32, float,    const struct RecF32 *x);
EALIB_DECL_DT(RecF64, struct RecF64, double,   const struct RecF64 *x);

/* Primitives */
EALIB_DECL_DT(I32, int32_t,  int32_t,  int32_t x);
EALIB_DECL_DT(I64, int64_t,  int64_t,  int64_t x);
EALIB_DECL_DT(U32, uint32_t, uint32_t, uint32_t x);
EALIB_DECL_DT(U64, uint64_t, uint64_t, uint64_t x);
EALIB_DECL_DT(F32, float,    float,    float x);
EALIB_DECL_DT(F64, double,   double,   double x);

#undef EALIB_DECL_DT

#ifdef __cplusplus
}
#endif

/* ========================================================================= *
 * C11 _Generic DISPATCH (CLRS Dynamic Table Calls)                          *
 * ========================================================================= */

#if !defined(__cplusplus) && defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L

#define EALIB_DT_PTR_DISPATCH(T, op) _Generic((T), \
    struct RecI32_dt*: EALIB_CAT(op, RecI32), \
    struct RecI64_dt*: EALIB_CAT(op, RecI64), \
    struct RecU32_dt*: EALIB_CAT(op, RecU32), \
    struct RecU64_dt*: EALIB_CAT(op, RecU64), \
    struct RecF32_dt*: EALIB_CAT(op, RecF32), \
    struct RecF64_dt*: EALIB_CAT(op, RecF64), \
    struct I32_dt*:    EALIB_CAT(op, I32),    \
    struct I64_dt*:    EALIB_CAT(op, I64),    \
    struct U32_dt*:    EALIB_CAT(op, U32),    \
    struct U64_dt*:    EALIB_CAT(op, U64),    \
    struct F32_dt*:    EALIB_CAT(op, F32),    \
    struct F64_dt*:    EALIB_CAT(op, F64)     \
)

#define EALIB_DT_PPTR_DISPATCH(T, op) _Generic((T), \
    struct RecI32_dt**: EALIB_CAT(op, RecI32), \
    struct RecI64_dt**: EALIB_CAT(op, RecI64), \
    struct RecU32_dt**: EALIB_CAT(op, RecU32), \
    struct RecU64_dt**: EALIB_CAT(op, RecU64), \
    struct RecF32_dt**: EALIB_CAT(op, RecF32), \
    struct RecF64_dt**: EALIB_CAT(op, RecF64), \
    struct I32_dt**:    EALIB_CAT(op, I32),    \
    struct I64_dt**:    EALIB_CAT(op, I64),    \
    struct U32_dt**:    EALIB_CAT(op, U32),    \
    struct U64_dt**:    EALIB_CAT(op, U64),    \
    struct F32_dt**:    EALIB_CAT(op, F32),    \
    struct F64_dt**:    EALIB_CAT(op, F64)     \
)

#define ea_table_init(T_ptr)                 EALIB_DT_PPTR_DISPATCH((T_ptr), table_init_)(T_ptr)
#define ea_table_free(T_ptr)                 EALIB_DT_PPTR_DISPATCH((T_ptr), table_free_)(T_ptr)
#define ea_table_insert(T, x)                EALIB_DT_PTR_DISPATCH((T), table_insert_)((T), (x))
#define ea_table_delete(T, out)              EALIB_DT_PTR_DISPATCH((T), table_delete_)((T), (out))
#define ea_table_linear_search(T, key, pos)  EALIB_DT_PTR_DISPATCH((T), table_linear_search_)((T), (key), (pos))
#define ea_table_binary_search(T, key, pos)  EALIB_DT_PTR_DISPATCH((T), table_binary_search_)((T), (key), (pos))

#endif /* C11 _Generic */

#endif
