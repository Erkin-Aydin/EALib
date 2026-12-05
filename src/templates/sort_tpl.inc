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

#define SORT_OP(op)      EALIB_CAT(op, SORT_SUFFIX)
#define EALIB_QS_THRESH  16
#define EALIB_QS_BLOCK   64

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

/* Single-pass deferred insertion sort with unguarded inner loop */
static void SORT_OP(final_insertion_sort_)(ELEM_TYPE* first, ELEM_TYPE* last)
{
    size_t n = (size_t)(last - first);
    if (n <= EALIB_QS_THRESH)
    {
        SORT_OP(insertion_sort_)(first, n);
        return;
    }

    /* Sort first EALIB_QS_THRESH elements so *first is guaranteed to be the global minimum */
    SORT_OP(insertion_sort_)(first, EALIB_QS_THRESH);

    /* Unguarded insertion sort: *first acts as sentinel, eliminating bounds check */
    for (ELEM_TYPE* cur = first + EALIB_QS_THRESH; cur < last; cur++)
    {
        ELEM_TYPE val = *cur;
        ELEM_TYPE* hole = cur;
        while (KEY_OF(val) < KEY_OF(*(hole - 1)))
        {
            *hole = *(hole - 1);
            hole--;
        }
        *hole = val;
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

/* Zero-swap median-of-3 pointer selection */
static inline ELEM_TYPE* SORT_OP(median3_)(ELEM_TYPE* a, ELEM_TYPE* b, ELEM_TYPE* c)
{
    if (KEY_OF(*a) < KEY_OF(*b))
    {
        if (KEY_OF(*b) < KEY_OF(*c)) return b;
        return (KEY_OF(*a) < KEY_OF(*c)) ? c : a;
    }
    if (KEY_OF(*a) < KEY_OF(*c)) return a;
    return (KEY_OF(*b) < KEY_OF(*c)) ? c : b;
}

/* Branchless BlockQuicksort PARTITION on half-open [first, last) */
static ELEM_TYPE* SORT_OP(block_partition_)(ELEM_TYPE* first, ELEM_TYPE* last)
{
    size_t n = (size_t)(last - first);
    size_t s2 = n >> 1; //to take the middle index
    ELEM_TYPE* pivot_ptr;

    if (n > 128)
    {
        /* Tukey's Ninther (median of 3 medians-of-3) for balanced splits
            Tukey's Ninther is a statistical estimator ıntroduced by John Tukey in 1978.
            It approximates median of a large number of values: It first divides the values into
            three parts and finds the median of each part. Later, the median of these three medians
            is taken as median. In this implementation, median-of-3 medians is used for each part too.
        */
        size_t s4 = n >> 2;
        ELEM_TYPE* m1 = SORT_OP(median3_)(first, first + s4, first + s2);
        ELEM_TYPE* m2 = SORT_OP(median3_)(first + 1, first + s2 - 1, last - 2);
        ELEM_TYPE* m3 = SORT_OP(median3_)(first + s2 + 1, last - 1 - s4, last - 1);
        pivot_ptr = SORT_OP(median3_)(m1, m2, m3);
    }
    else
    {
        pivot_ptr = SORT_OP(median3_)(first, first + s2, last - 1);
    }

    SORT_OP(sort_swap_)(first, pivot_ptr); //taking pivot out of range
    /* Hold only the scalar pivot key in a register during partitioning */
    __typeof__(KEY_OF(*first)) pivot_key = KEY_OF(*first);

    ELEM_TYPE* l = first + 1;
    ELEM_TYPE* r = last;

    uint8_t offsets_l[EALIB_QS_BLOCK];
    uint8_t offsets_r[EALIB_QS_BLOCK];
    size_t num_l = 0, num_r = 0;
    size_t start_l = 0, start_r = 0;

    while ((size_t)(r - l) >= 2 * EALIB_QS_BLOCK)
    {
        if (num_l == 0)
        {
            start_l = 0;
            for (uint8_t i = 0; i < EALIB_QS_BLOCK; )
            {
                offsets_l[num_l] = i; num_l += !(KEY_OF(l[i]) < pivot_key); i++;
                offsets_l[num_l] = i; num_l += !(KEY_OF(l[i]) < pivot_key); i++;
                offsets_l[num_l] = i; num_l += !(KEY_OF(l[i]) < pivot_key); i++;
                offsets_l[num_l] = i; num_l += !(KEY_OF(l[i]) < pivot_key); i++;
            }
        }
        if (num_r == 0)
        {
            start_r = 0;
            for (uint8_t i = 0; i < EALIB_QS_BLOCK; )
            {
                offsets_r[num_r] = i; num_r += !(pivot_key < KEY_OF(r[-1 - (ptrdiff_t)i])); i++;
                offsets_r[num_r] = i; num_r += !(pivot_key < KEY_OF(r[-1 - (ptrdiff_t)i])); i++;
                offsets_r[num_r] = i; num_r += !(pivot_key < KEY_OF(r[-1 - (ptrdiff_t)i])); i++;
                offsets_r[num_r] = i; num_r += !(pivot_key < KEY_OF(r[-1 - (ptrdiff_t)i])); i++;
            }
        }

        size_t num = (num_l < num_r) ? num_l : num_r;
        if (num > 0)
        {
            const uint8_t* ol = offsets_l + start_l;
            const uint8_t* or_ = offsets_r + start_r;
            ELEM_TYPE tmp = l[ol[0]];
            l[ol[0]] = r[-1 - (ptrdiff_t)or_[0]];
            for (size_t k = 1; k < num; k++)
            {
                r[-1 - (ptrdiff_t)or_[k - 1]] = l[ol[k]];
                l[ol[k]] = r[-1 - (ptrdiff_t)or_[k]];
            }
            r[-1 - (ptrdiff_t)or_[num - 1]] = tmp;
        }

        num_l -= num;
        num_r -= num;
        start_l += num;
        start_r += num;
        if (num_l == 0) l += EALIB_QS_BLOCK;
        if (num_r == 0) r -= EALIB_QS_BLOCK;
    }

    /* Finish the remaining < 2 * EALIB_QS_BLOCK elements */
    while (1)
    {
        while (l < r && KEY_OF(*l) < pivot_key) l++;
        while (l < r && pivot_key < KEY_OF(*(r - 1))) r--;
        if (l >= r) break;
        r--;
        SORT_OP(sort_swap_)(l, r);
        l++;
    }

    ELEM_TYPE* pivot_pos = l - 1;
    SORT_OP(sort_swap_)(first, pivot_pos);
    return pivot_pos;
}

static void SORT_OP(block_introsort_loop_)(ELEM_TYPE* first, ELEM_TYPE* last, int depth_limit)
{
    while ((size_t)(last - first) > EALIB_QS_THRESH)
    {
        if (depth_limit == 0)
        {
            SORT_OP(heapsort_)(first, (size_t)(last - first));
            return;
        }
        depth_limit--;

        ELEM_TYPE* q = SORT_OP(block_partition_)(first, last);

        /* Recurse on smaller half to guarantee O(log n) stack depth */
        if ((size_t)(q - first) < (size_t)(last - (q + 1)))
        {
            SORT_OP(block_introsort_loop_)(first, q, depth_limit);
            first = q + 1;
        }
        else
        {
            SORT_OP(block_introsort_loop_)(q + 1, last, depth_limit);
            last = q;
        }
    }
}

/* Block-Partitioned Introsort (BlockQuicksort + Heapsort guard + Insertion Sort) */
void SORT_OP(block_introsort_)(ELEM_TYPE* A, size_t n)
{
    if (n < 2) return;
    if (n <= EALIB_QS_THRESH)
    {
        SORT_OP(insertion_sort_)(A, n);
        return;
    }
    int depth_limit = 2 * fast_log2(n);
    SORT_OP(block_introsort_loop_)(A, A + n, depth_limit);
    SORT_OP(final_insertion_sort_)(A, A + n);
}

/* CLRS Ch. 8.3: RADIX-SORT(A, n) using Counting-Sort byte passes */
void SORT_OP(radix_sort_)(ELEM_TYPE* A, size_t n)
{
    if (n < 1024)
    {
        SORT_OP(block_introsort_)(A, n);
        return;
    }

    ELEM_TYPE* B = (ELEM_TYPE*)malloc(n * sizeof(ELEM_TYPE));
    if (!B)
    {
        SORT_OP(block_introsort_)(A, n);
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

#undef EALIB_QS_BLOCK
#undef EALIB_QS_THRESH
#undef SORT_OP
#undef SORT_SUFFIX
#undef ELEM_TYPE
#undef HEAP_TYPE
#undef HEAPIFY_FN
#undef KEY_OF
#undef RADIX_MAP
#undef RADIX_PASSES
