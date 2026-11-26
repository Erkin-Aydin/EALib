#define _GNU_SOURCE
#include "bitset.h"
#include <sys/mman.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int bitset_init(struct bitset **S, size_t univ_size)
{
    if (!S)
    {
        return BITSET_INPUT_ERR;
    }

    *S = (struct bitset *)malloc(sizeof(struct bitset));
    if (!(*S))
    {
        return BITSET_ALLOC_ERR;
    }

    (*S)->univ_size = univ_size;
    if (univ_size == 0)
    {
        (*S)->arr_size = 0;
        (*S)->arr = NULL;
        return BITSET_SUCCESS;
    }

    (*S)->arr_size = (univ_size - 1) / 64 + 1;

    size_t byte_size = (*S)->arr_size * sizeof(uint64_t);
    // This is done to actually allocate the memory in the RAM and prevent page faults. Please do NOT replace this with calloc or malloc
    (*S)->arr = (uint64_t *)mmap(NULL, byte_size, PROT_READ | PROT_WRITE,
            MAP_PRIVATE | MAP_ANONYMOUS | MAP_POPULATE, -1, 0);
    if ((*S)->arr == MAP_FAILED)
    {
        free(*S);
        *S = NULL;
        return BITSET_ALLOC_ERR;
    }

    return BITSET_SUCCESS;
}

/* CLRS INSERT(S, x) */
int bitset_insert(struct bitset *S, size_t x)
{
    if (!S)
    {
        return BITSET_INPUT_ERR;
    }

    if (x >= S->univ_size)
    {
        return BITSET_BOUNDS_ERR;
    }

    if (!S->arr)
    {
        return BITSET_INPUT_ERR;
    }

    S->arr[x >> 6] |= (1ULL << (x & 63));
    return BITSET_SUCCESS;
}

/* CLRS DELETE(S, x) */
int bitset_delete(struct bitset *S, size_t x)
{
    if (!S)
    {
        return BITSET_INPUT_ERR;
    }

    if (x >= S->univ_size)
    {
        return BITSET_BOUNDS_ERR;
    }

    if (!S->arr)
    {
        return BITSET_INPUT_ERR;
    }

    S->arr[x >> 6] &= ~(1ULL << (x & 63));
    return BITSET_SUCCESS;
}

/* CLRS SEARCH(S, x) */
int bitset_search(const struct bitset *S, size_t x, int *found)
{
    if (!S || !found)
    {
        return BITSET_INPUT_ERR;
    }

    if (x >= S->univ_size)
    {
        return BITSET_BOUNDS_ERR;
    }

    if (!S->arr)
    {
        return BITSET_INPUT_ERR;
    }

    *found = (S->arr[x >> 6] & (1ULL << (x & 63))) != 0;
    return BITSET_SUCCESS;
}

int bitset_clear(struct bitset *S)
{
    if (!S)
    {
        return BITSET_INPUT_ERR;
    }
    if (S->arr_size == 0)
    {
        return BITSET_SUCCESS;
    }
    if (!S->arr)
    {
        return BITSET_INPUT_ERR;
    }
    memset(S->arr, 0, S->arr_size * sizeof(uint64_t));
    return BITSET_SUCCESS;
}

int bitset_cardinality(const struct bitset *S, size_t *cardinality)
{
    if (!S || !cardinality)
    {
        return BITSET_INPUT_ERR;
    }
    if (S->arr_size == 0)
    {
        *cardinality = 0;
        return BITSET_SUCCESS;
    }
    if (!S->arr)
    {
        return BITSET_INPUT_ERR;
    }

    size_t count = 0;

#pragma GCC unroll 8
    for (size_t i = 0; i < S->arr_size; ++i)
    {
        count += (size_t)__builtin_popcountll(S->arr[i]);
    }

    *cardinality = count;
    return BITSET_SUCCESS;
}

int bitset_intersect(struct bitset *dest, const struct bitset *S1, const struct bitset *S2)
{
    if (!dest || !S1 || !S2)
        return BITSET_INPUT_ERR;

    if (dest->univ_size != S1->univ_size || S1->univ_size != S2->univ_size)
        return BITSET_BOUNDS_ERR;

    if (dest->arr_size == 0)
        return BITSET_SUCCESS;

    if (!dest->arr || !S1->arr || !S2->arr)
        return BITSET_INPUT_ERR;

#pragma GCC unroll 8
    for (size_t i = 0; i < dest->arr_size; ++i)
    {
        dest->arr[i] = S1->arr[i] & S2->arr[i];
    }

    return BITSET_SUCCESS;
}

int bitset_union(struct bitset *dest, const struct bitset *S1, const struct bitset *S2)
{
    if (!dest || !S1 || !S2)
        return BITSET_INPUT_ERR;

    if (dest->univ_size != S1->univ_size || S1->univ_size != S2->univ_size)
        return BITSET_BOUNDS_ERR;

    if (dest->arr_size == 0)
        return BITSET_SUCCESS;

    if (!dest->arr || !S1->arr || !S2->arr)
        return BITSET_INPUT_ERR;

#pragma GCC unroll 8
    for (size_t i = 0; i < dest->arr_size; ++i)
    {
        dest->arr[i] = S1->arr[i] | S2->arr[i];
    }

    return BITSET_SUCCESS;
}

int bitset_difference(struct bitset *dest, const struct bitset *S1, const struct bitset *S2)
{
    if (!dest || !S1 || !S2)
        return BITSET_INPUT_ERR;

    if (dest->univ_size != S1->univ_size || S1->univ_size != S2->univ_size)
        return BITSET_BOUNDS_ERR;

    if (dest->arr_size == 0)
        return BITSET_SUCCESS;

    if (!dest->arr || !S1->arr || !S2->arr)
        return BITSET_INPUT_ERR;

#pragma GCC unroll 8
    for (size_t i = 0; i < dest->arr_size; ++i)
    {
        dest->arr[i] = S1->arr[i] & ~(S2->arr[i]);
    }

    return BITSET_SUCCESS;
}

int bitset_free(struct bitset **S)
{
    if (!S || !(*S))
    {
        return BITSET_INPUT_ERR;
    }
    if ((*S)->arr && (*S)->arr_size > 0)
    {
        munmap((*S)->arr, (*S)->arr_size * sizeof(uint64_t));
    }
    free(*S);
    *S = NULL;
    return BITSET_SUCCESS;
}
