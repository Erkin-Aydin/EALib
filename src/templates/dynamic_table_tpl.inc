/* ========================================================================= *
 * Dynamic Table Template (.inc) — CLRS Ch. 17.4 Notation                    *
 * Required macros before including:                                         *
 *   DT_NAME           - e.g. RecI32, I32, F64                               *
 *   ELEM_TYPE         - e.g. struct RecI32, int32_t, double                 *
 *   KEY_TYPE          - e.g. int32_t, double                                *
 *   KEY_OF(x)         - e.g. ((x).key) or (x)                               *
 *   INSERT_PARAM      - e.g. const struct RecI32 *x  or  int32_t x          *
 *   INSERT_NULL_CHECK - e.g. if (!x) return;  or  (empty)                   *
 *   INSERT_VAL        - e.g. (*x)  or  x                                    *
 *   SORT_FN           - e.g. radix_sort_reci32, radix_sort_int32            *
 * ========================================================================= */

#define DT_STRUCT struct EALIB_CAT(DT_NAME, _dt)
#define DT_OP(op) EALIB_CAT(op, DT_NAME)

void DT_OP(table_init_)(DT_STRUCT **T)
{
    if (!T) return;

    *T = (DT_STRUCT *)malloc(sizeof(DT_STRUCT));
    if (*T == NULL)
    {
        return;
    }

    (*T)->table = (ELEM_TYPE *)malloc((size_t)BASE_DT_SIZE * sizeof(ELEM_TYPE));
    if ((*T)->table == NULL)
    {
        free(*T);
        *T = NULL;
        return;
    }

    (*T)->num = 0;
    (*T)->size = (size_t)BASE_DT_SIZE;
    (*T)->is_sorted = 1;
}

/* CLRS Ch. 17.4: TABLE-INSERT(T, x) */
void DT_OP(table_insert_)(DT_STRUCT *T, INSERT_PARAM)
{
    if (!T) return;
    INSERT_NULL_CHECK

    if (T->num == T->size)
    {
        if (T->size > SIZE_MAX / 2 / sizeof(ELEM_TYPE))
        {
            return;
        }
        size_t new_size = T->size * 2;
        ELEM_TYPE *new_table = (ELEM_TYPE *)realloc(T->table, new_size * sizeof(ELEM_TYPE));
        if (new_table == NULL)
        {
            return;
        }
        T->size = new_size;
        T->table = new_table;
    }

    T->table[T->num] = INSERT_VAL;
    T->num++;
    T->is_sorted = 0;
}

/* CLRS Ch. 17.4: TABLE-DELETE(T) (halves at load factor 1/4) */
void DT_OP(table_delete_)(DT_STRUCT *T, ELEM_TYPE *deleted_data)
{
    if (!T || T->num == 0)
    {
        return;
    }

    if (deleted_data != NULL)
    {
        *deleted_data = T->table[T->num - 1];
    }

    T->num--;

    if (T->num == T->size / 4 && T->size != BASE_DT_SIZE)
    {
        size_t new_size = T->size / 2;
        ELEM_TYPE *new_table = (ELEM_TYPE *)realloc(T->table, new_size * sizeof(ELEM_TYPE));
        if (new_table == NULL)
        {
            return;
        }
        T->size = new_size;
        T->table = new_table;
    }
}

/* CLRS Ex. 2.1-3: LINEAR-SEARCH */
int DT_OP(table_linear_search_)(DT_STRUCT *T, KEY_TYPE key, size_t *position)
{
    if (!T || T->num == 0) return 0;

    ELEM_TYPE *begin = T->table;
    ELEM_TYPE *end = begin + T->num;

#pragma GCC unroll 4
    for (ELEM_TYPE *ptr = begin; ptr < end; ptr++)
    {
        if (KEY_OF(*ptr) == key)
        {
            if (position) *position = (size_t)(ptr - begin);
            return 1;
        }
    }
    return 0;
}

/* CLRS Ex. 2.3-5: BINARY-SEARCH (with lazy RADIX-SORT) */
int DT_OP(table_binary_search_)(DT_STRUCT *T, KEY_TYPE key, size_t *position)
{
    if (!T || T->num == 0) return 0;

    if (!T->is_sorted)
    {
        SORT_FN(T->table, T->num);
        T->is_sorted = 1;
    }

    ELEM_TYPE *low = T->table;
    ELEM_TYPE *high = low + T->num;

    while (low < high)
    {
        ELEM_TYPE *mid = low + ((high - low) >> 1);
        if (KEY_OF(*mid) < key)
        {
            low = mid + 1;
        }
        else
        {
            high = mid;
        }
    }

    if (low < T->table + T->num && KEY_OF(*low) == key)
    {
        if (position) *position = (size_t)(low - T->table);
        return 1;
    }

    return 0;
}

void DT_OP(table_free_)(DT_STRUCT **T)
{
    if (T != NULL && *T != NULL)
    {
        free((*T)->table);
        free(*T);
        *T = NULL;
    }
}

#undef DT_OP
#undef DT_STRUCT
#undef DT_NAME
#undef ELEM_TYPE
#undef KEY_TYPE
#undef KEY_OF
#undef INSERT_PARAM
#undef INSERT_NULL_CHECK
#undef INSERT_VAL
#undef SORT_FN
