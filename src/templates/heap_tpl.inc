/* ========================================================================= *
 * Binary Heap Template (.inc) — CLRS Ch. 6 Notation                         *
 * Required macros before including:                                         *
 *   HEAP_TYPE   - e.g. HeapU32, HeapRecF64                                  *
 *   ELEM_TYPE   - e.g. uint32_t, struct RecF64                              *
 *   HEAP_SUFFIX - e.g. u32, recf64                                          *
 *   KEY_OF(x)   - e.g. (x) or ((x).key)                                     *
 * ========================================================================= */

#define HEAP_OP(op)    EALIB_CAT(op, HEAP_SUFFIX)
#define HEAP_PARENT(i) (((i) - 1) >> 1)
#define HEAP_LEFT(i)   (((i) << 1) + 1)
#define HEAP_RIGHT(i)  (((i) << 1) + 2)

static void HEAP_OP(heap_bubble_up_)(HEAP_TYPE* A, size_t i)
{
    ELEM_TYPE key = A->data[i];
    if (A->is_min_heap)
    {
        while (i > 0)
        {
            size_t p = HEAP_PARENT(i);
            if (!(KEY_OF(key) < KEY_OF(A->data[p]))) break;
            A->data[i] = A->data[p];
            i = p;
        }
    }
    else
    {
        while (i > 0)
        {
            size_t p = HEAP_PARENT(i);
            if (!(KEY_OF(key) > KEY_OF(A->data[p]))) break;
            A->data[i] = A->data[p];
            i = p;
        }
    }
    A->data[i] = key;
}

/* CLRS MAX-HEAPIFY(A, i) / MIN-HEAPIFY(A, i) */
void HEAP_OP(heapify_)(HEAP_TYPE* A, size_t i)
{
    size_t heap_size = A->heap_size;
    if (i >= heap_size) return;

    ELEM_TYPE val = A->data[i];
    size_t half = heap_size >> 1;

    if (A->is_min_heap)
    {
        while (i < half)
        {
            size_t l = HEAP_LEFT(i);
            size_t r = HEAP_RIGHT(i);
            size_t smallest = l;
            if (r < heap_size && KEY_OF(A->data[r]) < KEY_OF(A->data[l]))
            {
                smallest = r;
            }
            if (!(KEY_OF(A->data[smallest]) < KEY_OF(val))) break;
            A->data[i] = A->data[smallest];
            i = smallest;
        }
    }
    else
    {
        while (i < half)
        {
            size_t l = HEAP_LEFT(i);
            size_t r = HEAP_RIGHT(i);
            size_t largest = l;
            if (r < heap_size && KEY_OF(A->data[r]) > KEY_OF(A->data[l]))
            {
                largest = r;
            }
            if (!(KEY_OF(A->data[largest]) > KEY_OF(val))) break;
            A->data[i] = A->data[largest];
            i = largest;
        }
    }
    A->data[i] = val;
}

HEAP_TYPE* HEAP_OP(heap_init_)(size_t initial_length, int is_min_heap)
{
    HEAP_TYPE* A = (HEAP_TYPE*)malloc(sizeof(HEAP_TYPE));
    if (!A) return NULL;

    if (initial_length == 0) initial_length = 16;
    if (initial_length > SIZE_MAX / sizeof(ELEM_TYPE))
    {
        free(A);
        return NULL;
    }

    A->data = (ELEM_TYPE*)malloc(initial_length * sizeof(ELEM_TYPE));
    if (!A->data)
    {
        free(A);
        return NULL;
    }

    A->heap_size = 0;
    A->length = initial_length;
    A->is_min_heap = is_min_heap;
    return A;
}

/* CLRS BUILD-MAX-HEAP(A) / BUILD-MIN-HEAP(A) */
HEAP_TYPE* HEAP_OP(build_heap_)(const ELEM_TYPE* arr, size_t n, int is_min_heap)
{
    HEAP_TYPE* A = HEAP_OP(heap_init_)(n, is_min_heap);
    if (!A) return NULL;

    if (n > 0 && arr)
    {
        memcpy(A->data, arr, n * sizeof(ELEM_TYPE));
        A->heap_size = n;
        for (size_t i = n / 2; i-- > 0; )
        {
            HEAP_OP(heapify_)(A, i);
        }
    }
    return A;
}

void HEAP_OP(heap_free_)(HEAP_TYPE* A)
{
    if (A)
    {
        free(A->data);
        free(A);
    }
}

/* CLRS MAX-HEAP-INSERT(A, key) / MIN-HEAP-INSERT(A, key) */
int HEAP_OP(heap_insert_)(HEAP_TYPE* A, ELEM_TYPE key)
{
    if (!A) return 0;

    if (A->heap_size >= A->length)
    {
        if (A->length > SIZE_MAX / 2 / sizeof(ELEM_TYPE)) return 0;
        size_t new_len = A->length * 2;
        ELEM_TYPE* new_data = (ELEM_TYPE*)realloc(A->data, new_len * sizeof(ELEM_TYPE));
        if (!new_data) return 0;
        A->data = new_data;
        A->length = new_len;
    }

    A->data[A->heap_size] = key;
    A->heap_size++;
    HEAP_OP(heap_bubble_up_)(A, A->heap_size - 1);
    return 1;
}

/* CLRS HEAP-EXTRACT-MAX(A) / HEAP-EXTRACT-MIN(A) */
int HEAP_OP(heap_extract_)(HEAP_TYPE* A, ELEM_TYPE* out)
{
    if (!A || A->heap_size == 0) return 0;

    if (out) *out = A->data[0];

    A->heap_size--;
    if (A->heap_size > 0)
    {
        A->data[0] = A->data[A->heap_size];
        HEAP_OP(heapify_)(A, 0);
    }
    return 1;
}

/* CLRS HEAP-MINIMUM(A) */
int HEAP_OP(heap_minimum_)(const HEAP_TYPE* A, ELEM_TYPE* out)
{
    if (!A || A->heap_size == 0 || !A->is_min_heap) return 0;
    if (out) *out = A->data[0];
    return 1;
}

/* CLRS HEAP-MAXIMUM(A) */
int HEAP_OP(heap_maximum_)(const HEAP_TYPE* A, ELEM_TYPE* out)
{
    if (!A || A->heap_size == 0 || A->is_min_heap) return 0;
    if (out) *out = A->data[0];
    return 1;
}

#undef HEAP_PARENT
#undef HEAP_LEFT
#undef HEAP_RIGHT
#undef HEAP_OP
#undef HEAP_TYPE
#undef ELEM_TYPE
#undef HEAP_SUFFIX
#undef KEY_OF
