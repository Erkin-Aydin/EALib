#ifndef _BITSET_H_
#define _BITSET_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BITSET_SUCCESS 0
#define BITSET_ALLOC_ERR 1
#define BITSET_INPUT_ERR 2
#define BITSET_BOUNDS_ERR 3

struct bitset {
    size_t univ_size;
    size_t arr_size;
    uint64_t *arr;
};

int bitset_init(struct bitset **S, size_t univ_size);

/* CLRS Dynamic-Set Operations: INSERT(S, x), DELETE(S, x), SEARCH(S, x) */
int bitset_insert(struct bitset *S, size_t x);
int bitset_delete(struct bitset *S, size_t x);
int bitset_search(const struct bitset *S, size_t x, int *found);

int bitset_clear(struct bitset *S);
int bitset_cardinality(const struct bitset *S, size_t *cardinality);

/* Bulk Set Algebra: S1 cap S2, S1 cup S2, S1 \ S2 */
int bitset_intersect(struct bitset *dest, const struct bitset *S1, const struct bitset *S2);
int bitset_union(struct bitset *dest, const struct bitset *S1, const struct bitset *S2);
int bitset_difference(struct bitset *dest, const struct bitset *S1, const struct bitset *S2);

int bitset_free(struct bitset **S);

#ifdef __cplusplus
}
#endif

#endif
