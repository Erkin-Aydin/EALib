/* ========================================================================= *
 * Sorting Suite Template (.inc) — CLRS Ch. 2, 6, 7, 8 Notation              *
 * Required macros before including:                                         *
 *   SORT_SUFFIX  - e.g. uint32, recf64                                      *
 *   ELEM_TYPE    - e.g. uint32_t, struct RecF64                             *
 *   HEAP_TYPE    - e.g. HeapU32, HeapRecF64                                 *
 *   HEAPIFY_FN   - e.g. heapify_u32, heapify_recf64                         *
 *   KEY_OF(x)    - e.g. (x) or ((x).key)                                    *
 *   RADIX_MAP(k) - e.g. map_u32(k), map_f64(k)                              *
 *   RADIX_PASSES - 4 (32-bit keys) or 8 (64-bit keys)                       *
 * ========================================================================= */

#define SORT_OP(op) EALIB_CAT(op, SORT_SUFFIX)

static inline void SORT_OP(sort_swap_)(ELEM_TYPE* a, ELEM_TYPE* b)
{
    ELEM_TYPE tmp = *a;
    *a = *b;
    *b = tmp;
}

/* CLRS Ch. 2.1: INSERTION-SORT(A, n) */
void SORT_OP(insertion_sort_)(ELEM_TYPE* A, size_t n)
{
    for (size_t j = 1; j < n; j++)
    {
        ELEM_TYPE key = A[j];
        size_t i = j;
        while (i > 0 && KEY_OF(A[i - 1]) > KEY_OF(key))
        {
            A[i] = A[i - 1];
            i--;
        }
        A[i] = key;
    }
}

/* CLRS Ch. 6.4: HEAPSORT(A, n) */
void SORT_OP(heapsort_)(ELEM_TYPE* A, size_t n)
{
    if (n < 2) return;

    HEAP_TYPE h;
    h.data = A;
    h.heap_size = n;
    h.length = n;
    h.is_min_heap = 0;

    /* BUILD-MAX-HEAP(A) */
    for (size_t i = n / 2; i-- > 0; )
    {
        HEAPIFY_FN(&h, i);
    }

    for (size_t i = n - 1; i > 0; i--)
    {
        ELEM_TYPE tmp = h.data[0];
        h.data[0] = h.data[i];
        h.data[i] = tmp;
        h.heap_size--;
        HEAPIFY_FN(&h, 0);
    }
}

/* CLRS Ch. 7: QUICKSORT(A, p, r) with Hoare PARTITION + Heapsort depth guard */
static inline size_t SORT_OP(hoare_partition_)(ELEM_TYPE* A, size_t p, size_t r)
{
    size_t mid = p + ((r - p) >> 1);
    if (KEY_OF(A[mid]) < KEY_OF(A[p]))   SORT_OP(sort_swap_)(&A[mid], &A[p]);
    if (KEY_OF(A[r])   < KEY_OF(A[p]))   SORT_OP(sort_swap_)(&A[r],   &A[p]);
    if (KEY_OF(A[r])   < KEY_OF(A[mid])) SORT_OP(sort_swap_)(&A[r],   &A[mid]);

    ELEM_TYPE pivot = A[mid];
    size_t i = p;
    size_t j = r;

    while (1)
    {
        while (KEY_OF(A[i]) < KEY_OF(pivot)) i++;
        while (KEY_OF(A[j]) > KEY_OF(pivot)) j--;
        if (i >= j) return j;
        SORT_OP(sort_swap_)(&A[i], &A[j]);
        i++;
        j--;
    }
}

void SORT_OP(introsort_)(ELEM_TYPE* A, size_t p, size_t r, int depth_limit)
{
    while (r > p && r - p > 16)
    {
        if (depth_limit == 0)
        {
            SORT_OP(heapsort_)(A + p, r - p + 1);
            return;
        }
        depth_limit--;

        size_t q = SORT_OP(hoare_partition_)(A, p, r);

        if (q - p < r - q)
        {
            SORT_OP(introsort_)(A, p, q, depth_limit);
            p = q + 1;
        }
        else
        {
            SORT_OP(introsort_)(A, q + 1, r, depth_limit);
            r = q;
        }
    }
    if (r > p)
    {
        SORT_OP(insertion_sort_)(A + p, r - p + 1);
    }
}

void SORT_OP(quicksort_)(ELEM_TYPE* A, size_t n)
{
    if (n < 2) return;
    if (n <= 32)
    {
        SORT_OP(insertion_sort_)(A, n);
        return;
    }
    int depth_limit = 2 * fast_log2(n);
    SORT_OP(introsort_)(A, 0, n - 1, depth_limit);
}

/* CLRS Ch. 8.3: RADIX-SORT(A, n) using Counting-Sort byte passes */
void SORT_OP(radix_sort_)(ELEM_TYPE* A, size_t n)
{
    if (n < 1024)
    {
        SORT_OP(quicksort_)(A, n);
        return;
    }

    ELEM_TYPE* B = (ELEM_TYPE*)malloc(n * sizeof(ELEM_TYPE));
    if (!B)
    {
        SORT_OP(quicksort_)(A, n);
        return;
    }

    ELEM_TYPE* src = A;
    ELEM_TYPE* dst = B;

    for (int d = 0; d < RADIX_PASSES; d++)
    {
        int shift = d * 8;
        size_t C[256] = {0};

        for (size_t j = 0; j < n; j++)
        {
            C[(RADIX_MAP(KEY_OF(src[j])) >> shift) & 0xFF]++;
        }

        size_t pos[256];
        pos[0] = 0;
        for (int i = 1; i < 256; i++)
        {
            pos[i] = pos[i - 1] + C[i - 1];
        }

        for (size_t j = 0; j < n; j++)
        {
            dst[pos[(RADIX_MAP(KEY_OF(src[j])) >> shift) & 0xFF]++] = src[j];
        }

        ELEM_TYPE* swap_buf = src;
        src = dst;
        dst = swap_buf;
    }

    if (src != A)
    {
        memcpy(A, src, n * sizeof(ELEM_TYPE));
    }
    free(B);
}

#undef SORT_OP
#undef SORT_SUFFIX
#undef ELEM_TYPE
#undef HEAP_TYPE
#undef HEAPIFY_FN
#undef KEY_OF
#undef RADIX_MAP
#undef RADIX_PASSES
