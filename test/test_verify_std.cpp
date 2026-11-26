#include <algorithm>
#include <bitset>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <queue>
#include <random>
#include <type_traits>
#include <vector>

#include <boost/dynamic_bitset.hpp>

#include "bitset.h"
#include "dynamic_table.h"
#include "heap.h"
#include "sort.h"

/* ========================================================================= *
 * Helpers & Type Traits for All 12 EALib Types (CLRS API)                   *
 * ========================================================================= */

template <typename T> struct IsRecord : std::false_type {};
template <> struct IsRecord<RecU32> : std::true_type {};
template <> struct IsRecord<RecI32> : std::true_type {};
template <> struct IsRecord<RecF32> : std::true_type {};
template <> struct IsRecord<RecU64> : std::true_type {};
template <> struct IsRecord<RecI64> : std::true_type {};
template <> struct IsRecord<RecF64> : std::true_type {};

template <typename T>
auto get_key(const T& x) {
    if constexpr (IsRecord<T>::value) return x.key;
    else return x;
}

template <typename T>
bool key_less(const T& a, const T& b) {
    return get_key(a) < get_key(b);
}

template <typename T>
bool key_greater(const T& a, const T& b) {
    return get_key(a) > get_key(b);
}

template <typename T>
bool pair_less(const T& a, const T& b) {
    if (get_key(a) != get_key(b)) return get_key(a) < get_key(b);
    if constexpr (IsRecord<T>::value) {
        return reinterpret_cast<uintptr_t>(a.data) < reinterpret_cast<uintptr_t>(b.data);
    } else {
        return false;
    }
}

template <typename T>
bool exact_equal(const T& a, const T& b) {
    if constexpr (IsRecord<T>::value) {
        return a.key == b.key && a.data == b.data;
    } else {
        return a == b;
    }
}

template <typename T> struct TypeTraits;

#define DEFINE_PRIMITIVE_TRAITS(T, SORT_SFX, HEAP_T, HEAP_SFX, DT_NAME) \
template <> struct TypeTraits<T> { \
    using KeyType = T; \
    using HeapType = HEAP_T; \
    using DtType = struct DT_NAME##_dt; \
    static const char* name() { return #T; } \
    static void sort_radix(T* A, size_t n) { radix_sort_##SORT_SFX(A, n); } \
    static void sort_block_intro(T* A, size_t n) { block_introsort_##SORT_SFX(A, n); } \
    static void sort_heap(T* A, size_t n) { heapsort_##SORT_SFX(A, n); } \
    static void sort_ins(T* A, size_t n) { insertion_sort_##SORT_SFX(A, n); } \
    static HeapType* heap_init(size_t c, int m) { return heap_init_##HEAP_SFX(c, m); } \
    static HeapType* build_heap(const T* A, size_t n, int m) { return build_heap_##HEAP_SFX(A, n, m); } \
    static void heap_free(HeapType* A) { heap_free_##HEAP_SFX(A); } \
    static int heap_insert(HeapType* A, T v) { return heap_insert_##HEAP_SFX(A, v); } \
    static int heap_extract(HeapType* A, T* o) { return heap_extract_##HEAP_SFX(A, o); } \
    static int heap_min(const HeapType* A, T* o) { return heap_minimum_##HEAP_SFX(A, o); } \
    static int heap_max(const HeapType* A, T* o) { return heap_maximum_##HEAP_SFX(A, o); } \
    static void dt_init(DtType** t) { table_init_##DT_NAME(t); } \
    static void dt_insert(DtType* t, const T& v) { table_insert_##DT_NAME(t, v); } \
    static void dt_delete(DtType* t, T* o) { table_delete_##DT_NAME(t, o); } \
    static int dt_lin(DtType* t, KeyType k, size_t* p) { return table_linear_search_##DT_NAME(t, k, p); } \
    static int dt_bin(DtType* t, KeyType k, size_t* p) { return table_binary_search_##DT_NAME(t, k, p); } \
    static void dt_free(DtType** t) { table_free_##DT_NAME(t); } \
};

#define DEFINE_RECORD_TRAITS(T, KEY_T, SORT_SFX, HEAP_T, HEAP_SFX, DT_NAME) \
template <> struct TypeTraits<T> { \
    using KeyType = KEY_T; \
    using HeapType = HEAP_T; \
    using DtType = struct DT_NAME##_dt; \
    static const char* name() { return #T; } \
    static void sort_radix(T* A, size_t n) { radix_sort_##SORT_SFX(A, n); } \
    static void sort_block_intro(T* A, size_t n) { block_introsort_##SORT_SFX(A, n); } \
    static void sort_heap(T* A, size_t n) { heapsort_##SORT_SFX(A, n); } \
    static void sort_ins(T* A, size_t n) { insertion_sort_##SORT_SFX(A, n); } \
    static HeapType* heap_init(size_t c, int m) { return heap_init_##HEAP_SFX(c, m); } \
    static HeapType* build_heap(const T* A, size_t n, int m) { return build_heap_##HEAP_SFX(A, n, m); } \
    static void heap_free(HeapType* A) { heap_free_##HEAP_SFX(A); } \
    static int heap_insert(HeapType* A, T v) { return heap_insert_##HEAP_SFX(A, v); } \
    static int heap_extract(HeapType* A, T* o) { return heap_extract_##HEAP_SFX(A, o); } \
    static int heap_min(const HeapType* A, T* o) { return heap_minimum_##HEAP_SFX(A, o); } \
    static int heap_max(const HeapType* A, T* o) { return heap_maximum_##HEAP_SFX(A, o); } \
    static void dt_init(DtType** t) { table_init_##DT_NAME(t); } \
    static void dt_insert(DtType* t, const T& v) { table_insert_##DT_NAME(t, &v); } \
    static void dt_delete(DtType* t, T* o) { table_delete_##DT_NAME(t, o); } \
    static int dt_lin(DtType* t, KeyType k, size_t* p) { return table_linear_search_##DT_NAME(t, k, p); } \
    static int dt_bin(DtType* t, KeyType k, size_t* p) { return table_binary_search_##DT_NAME(t, k, p); } \
    static void dt_free(DtType** t) { table_free_##DT_NAME(t); } \
};

DEFINE_PRIMITIVE_TRAITS(uint32_t, uint32, HeapU32, u32, U32)
DEFINE_PRIMITIVE_TRAITS(int32_t,  int32,  HeapI32, i32, I32)
DEFINE_PRIMITIVE_TRAITS(float,    float,  HeapF32, f32, F32)
DEFINE_PRIMITIVE_TRAITS(uint64_t, uint64, HeapU64, u64, U64)
DEFINE_PRIMITIVE_TRAITS(int64_t,  int64,  HeapI64, i64, I64)
DEFINE_PRIMITIVE_TRAITS(double,   double, HeapF64, f64, F64)

DEFINE_RECORD_TRAITS(RecU32, uint32_t, recu32, HeapRecU32, recu32, RecU32)
DEFINE_RECORD_TRAITS(RecI32, int32_t,  reci32, HeapRecI32, reci32, RecI32)
DEFINE_RECORD_TRAITS(RecF32, float,    recf32, HeapRecF32, recf32, RecF32)
DEFINE_RECORD_TRAITS(RecU64, uint64_t, recu64, HeapRecU64, recu64, RecU64)
DEFINE_RECORD_TRAITS(RecI64, int64_t,  reci64, HeapRecI64, reci64, RecI64)
DEFINE_RECORD_TRAITS(RecF64, double,   recf64, HeapRecF64, recf64, RecF64)

enum class DistKind { Random, Sorted, Reversed, AllEqual, FewUnique, Extremes };

template <typename T>
std::vector<T> generate_data(size_t n, DistKind kind, uint32_t seed) {
    using K = typename TypeTraits<T>::KeyType;
    std::mt19937_64 rng(seed);
    std::vector<T> data(n);

    auto make_item = [&](K key, size_t idx) -> T {
        if constexpr (IsRecord<T>::value) {
            T rec;
            rec.key = key;
            rec.data = reinterpret_cast<void*>(static_cast<uintptr_t>(idx + 1));
            return rec;
        } else {
            (void)idx;
            return key;
        }
    };

    for (size_t i = 0; i < n; ++i) {
        K key{};
        if (kind == DistKind::AllEqual) {
            key = static_cast<K>(42);
        } else if (kind == DistKind::FewUnique) {
            int bucket = static_cast<int>(rng() % 5) - 2;
            if constexpr (std::is_unsigned_v<K>) key = static_cast<K>(bucket + 2);
            else key = static_cast<K>(bucket);
        } else if (kind == DistKind::Extremes) {
            if constexpr (std::is_floating_point_v<K>) {
                static const K vals[] = {
                    static_cast<K>(-0.0), static_cast<K>(0.0),
                    -std::numeric_limits<K>::max(), std::numeric_limits<K>::max(),
                    -std::numeric_limits<K>::min(), std::numeric_limits<K>::min(),
                    static_cast<K>(-1.5), static_cast<K>(1.5)
                };
                key = vals[rng() % 8];
            } else {
                static const K vals[] = {
                    std::numeric_limits<K>::min(), std::numeric_limits<K>::max(),
                    static_cast<K>(0), static_cast<K>(1),
                    static_cast<K>(std::numeric_limits<K>::max() - 1),
                    static_cast<K>(std::numeric_limits<K>::min() + 1)
                };
                key = vals[rng() % 6];
            }
        } else {
            if constexpr (std::is_floating_point_v<K>) {
                std::uniform_real_distribution<K> dist(static_cast<K>(-1e5), static_cast<K>(1e5));
                key = dist(rng);
            } else {
                std::uniform_int_distribution<K> dist(std::numeric_limits<K>::min() / 2,
                                                      std::numeric_limits<K>::max() / 2);
                key = dist(rng);
            }
        }
        data[i] = make_item(key, i);
    }

    if (kind == DistKind::Sorted) {
        std::sort(data.begin(), data.end(), key_less<T>);
    } else if (kind == DistKind::Reversed) {
        std::sort(data.begin(), data.end(), key_greater<T>);
    }
    return data;
}

/* ========================================================================= *
 * 1. Differential Verification: Sort vs std::stable_sort / std::sort        *
 * ========================================================================= */

template <typename T>
void verify_sorted_matches_std(const std::vector<T>& actual,
                               const std::vector<T>& expected_stable,
                               bool check_stability) {
    assert(actual.size() == expected_stable.size());
    for (size_t i = 0; i < actual.size(); ++i) {
        if (check_stability) {
            assert(exact_equal(actual[i], expected_stable[i]));
        } else {
            assert(get_key(actual[i]) == get_key(expected_stable[i]));
        }
    }
    if constexpr (IsRecord<T>::value) {
        if (!check_stability) {
            std::vector<T> a_copy = actual;
            std::vector<T> e_copy = expected_stable;
            std::sort(a_copy.begin(), a_copy.end(), pair_less<T>);
            std::sort(e_copy.begin(), e_copy.end(), pair_less<T>);
            for (size_t i = 0; i < a_copy.size(); ++i) {
                assert(exact_equal(a_copy[i], e_copy[i]));
            }
        }
    }
}

template <typename T>
void verify_sort_for_type() {
    const std::vector<size_t> sizes = { 0, 1, 2, 3, 15, 16, 17, 31, 32, 33, 100, 1023, 1024, 1025, 4096 };
    const std::vector<DistKind> dists = {
        DistKind::Random, DistKind::Sorted, DistKind::Reversed,
        DistKind::AllEqual, DistKind::FewUnique, DistKind::Extremes
    };

    uint32_t seed = 1000;
    for (size_t n : sizes) {
        for (DistKind d : dists) {
            auto orig = generate_data<T>(n, d, seed++);
            auto expected = orig;
            std::stable_sort(expected.begin(), expected.end(), key_less<T>);

            // 1. RADIX-SORT
            auto work = orig;
            TypeTraits<T>::sort_radix(work.data(), work.size());
            bool expect_stable = (n >= 1024) && (d != DistKind::Extremes || !std::is_floating_point_v<typename TypeTraits<T>::KeyType>);
            verify_sorted_matches_std(work, expected, expect_stable);

            // 2. BLOCK-INTROSORT
            work = orig;
            TypeTraits<T>::sort_block_intro(work.data(), work.size());
            verify_sorted_matches_std(work, expected, false);

            // 3. HEAPSORT
            work = orig;
            TypeTraits<T>::sort_heap(work.data(), work.size());
            verify_sorted_matches_std(work, expected, false);

            // 4. INSERTION-SORT
            if (n <= 1025) {
                work = orig;
                TypeTraits<T>::sort_ins(work.data(), work.size());
                verify_sorted_matches_std(work, expected, true);
            }
        }
    }
}

/* ========================================================================= *
 * 2. Differential Verification: Binary Heap vs std::priority_queue          *
 * ========================================================================= */

template <typename T>
struct MaxCmp {
    bool operator()(const T& a, const T& b) const { return get_key(a) < get_key(b); }
};

template <typename T>
struct MinCmp {
    bool operator()(const T& a, const T& b) const { return get_key(a) > get_key(b); }
};

template <typename T, typename PQ>
void verify_heap_mode(int is_min_heap, uint32_t seed) {
    auto items = generate_data<T>(2000, DistKind::Random, seed);
    auto* heap = TypeTraits<T>::heap_init(4, is_min_heap);
    assert(heap != nullptr);
    PQ pq;

    std::vector<T> ea_extracted, pq_extracted;
    std::mt19937 rng(seed + 77);
    size_t idx = 0;

    while (idx < items.size()) {
        bool do_insert = pq.empty() || (rng() % 100 < 60);
        if (do_insert) {
            assert(TypeTraits<T>::heap_insert(heap, items[idx]) == 1);
            pq.push(items[idx]);
            idx++;
        } else {
            T ea_top{}, ea_val{};
            if (is_min_heap) {
                assert(TypeTraits<T>::heap_min(heap, &ea_top) == 1);
                assert(TypeTraits<T>::heap_max(heap, &ea_val) == 0);
            } else {
                assert(TypeTraits<T>::heap_max(heap, &ea_top) == 1);
                assert(TypeTraits<T>::heap_min(heap, &ea_val) == 0);
            }
            assert(get_key(ea_top) == get_key(pq.top()));
            assert(TypeTraits<T>::heap_extract(heap, &ea_val) == 1);
            assert(get_key(ea_val) == get_key(pq.top()));
            ea_extracted.push_back(ea_val);
            pq_extracted.push_back(pq.top());
            pq.pop();
        }
        assert(heap->heap_size == pq.size());
    }

    while (!pq.empty()) {
        T ea_top{}, ea_val{};
        if (is_min_heap) assert(TypeTraits<T>::heap_min(heap, &ea_top) == 1);
        else             assert(TypeTraits<T>::heap_max(heap, &ea_top) == 1);
        assert(get_key(ea_top) == get_key(pq.top()));
        assert(TypeTraits<T>::heap_extract(heap, &ea_val) == 1);
        assert(get_key(ea_val) == get_key(pq.top()));
        ea_extracted.push_back(ea_val);
        pq_extracted.push_back(pq.top());
        pq.pop();
    }
    T dummy{};
    assert(TypeTraits<T>::heap_extract(heap, &dummy) == 0);
    TypeTraits<T>::heap_free(heap);

    std::sort(ea_extracted.begin(), ea_extracted.end(), pair_less<T>);
    std::sort(pq_extracted.begin(), pq_extracted.end(), pair_less<T>);
    assert(ea_extracted.size() == pq_extracted.size());
    for (size_t i = 0; i < ea_extracted.size(); ++i) {
        assert(exact_equal(ea_extracted[i], pq_extracted[i]));
    }

    // BUILD-HEAP across edge & medium sizes
    for (size_t n : { size_t(0), size_t(1), size_t(2), size_t(15), size_t(16), size_t(17), size_t(1500) }) {
        auto arr = generate_data<T>(n, DistKind::FewUnique, seed + static_cast<uint32_t>(n));
        auto* h2 = TypeTraits<T>::build_heap(arr.data(), arr.size(), is_min_heap);
        assert(h2 != nullptr);
        PQ pq2(arr.begin(), arr.end());
        assert(h2->heap_size == pq2.size());

        std::vector<T> ea_out, pq_out;
        while (!pq2.empty()) {
            T v{};
            assert(TypeTraits<T>::heap_extract(h2, &v) == 1);
            assert(get_key(v) == get_key(pq2.top()));
            ea_out.push_back(v);
            pq_out.push_back(pq2.top());
            pq2.pop();
        }
        TypeTraits<T>::heap_free(h2);

        std::sort(ea_out.begin(), ea_out.end(), pair_less<T>);
        std::sort(pq_out.begin(), pq_out.end(), pair_less<T>);
        for (size_t i = 0; i < ea_out.size(); ++i) {
            assert(exact_equal(ea_out[i], pq_out[i]));
        }
    }
}

template <typename T>
void verify_heap_for_type() {
    verify_heap_mode<T, std::priority_queue<T, std::vector<T>, MinCmp<T>>>(1, 2001);
    verify_heap_mode<T, std::priority_queue<T, std::vector<T>, MaxCmp<T>>>(0, 3001);
}

/* ========================================================================= *
 * 3. Differential Verification: Bitset vs std::bitset & boost::dynamic_bitset
 * ========================================================================= */

template <size_t N>
void verify_bitset_eq(const struct bitset* bs, const std::bitset<N>& ref, const boost::dynamic_bitset<>& bref) {
    size_t card = 0;
    assert(bitset_cardinality(bs, &card) == BITSET_SUCCESS);
    assert(card == ref.count());
    assert(card == bref.count());

    for (size_t i = 0; i < N; ++i) {
        int found = -1;
        assert(bitset_search(bs, i, &found) == BITSET_SUCCESS);
        assert((found != 0) == ref.test(i));
        assert((found != 0) == bref.test(i));
    }
}

template <size_t N>
void verify_bitset_size() {
    struct bitset *a = nullptr, *b = nullptr, *d = nullptr;
    assert(bitset_init(&a, N) == BITSET_SUCCESS);
    assert(bitset_init(&b, N) == BITSET_SUCCESS);
    assert(bitset_init(&d, N) == BITSET_SUCCESS);

    std::bitset<N> ref_a, ref_b, ref_d;
    boost::dynamic_bitset<> bref_a(N), bref_b(N), bref_d(N);

    std::mt19937 rng(42 + static_cast<uint32_t>(N));
    std::uniform_int_distribution<size_t> idx_dist(0, N - 1);

    for (size_t step = 0; step < N * 2 + 10; ++step) {
        size_t idx = idx_dist(rng);
        if (rng() % 3 != 0) {
            assert(bitset_insert(a, idx) == BITSET_SUCCESS);
            ref_a.set(idx);
            bref_a.set(idx);
        } else {
            assert(bitset_delete(a, idx) == BITSET_SUCCESS);
            ref_a.reset(idx);
            bref_a.reset(idx);
        }
        size_t idx2 = idx_dist(rng);
        assert(bitset_insert(b, idx2) == BITSET_SUCCESS);
        ref_b.set(idx2);
        bref_b.set(idx2);
    }

    verify_bitset_eq(a, ref_a, bref_a);
    verify_bitset_eq(b, ref_b, bref_b);

    assert(bitset_intersect(d, a, b) == BITSET_SUCCESS);
    ref_d = ref_a & ref_b;
    bref_d = bref_a & bref_b;
    verify_bitset_eq(d, ref_d, bref_d);

    assert(bitset_union(d, a, b) == BITSET_SUCCESS);
    ref_d = ref_a | ref_b;
    bref_d = bref_a | bref_b;
    verify_bitset_eq(d, ref_d, bref_d);

    assert(bitset_difference(d, a, b) == BITSET_SUCCESS);
    ref_d = ref_a & ~ref_b;
    bref_d = bref_a - bref_b;
    verify_bitset_eq(d, ref_d, bref_d);

    // In-place aliasing (dest == src1)
    assert(bitset_union(d, d, b) == BITSET_SUCCESS);
    ref_d |= ref_b;
    bref_d |= bref_b;
    verify_bitset_eq(d, ref_d, bref_d);

    assert(bitset_intersect(d, d, a) == BITSET_SUCCESS);
    ref_d &= ref_a;
    bref_d &= bref_a;
    verify_bitset_eq(d, ref_d, bref_d);

    assert(bitset_difference(d, d, b) == BITSET_SUCCESS);
    ref_d &= ~ref_b;
    bref_d -= bref_b;
    verify_bitset_eq(d, ref_d, bref_d);

    assert(bitset_clear(d) == BITSET_SUCCESS);
    ref_d.reset();
    bref_d.reset();
    verify_bitset_eq(d, ref_d, bref_d);

    assert(bitset_free(&a) == BITSET_SUCCESS && a == nullptr);
    assert(bitset_free(&b) == BITSET_SUCCESS && b == nullptr);
    assert(bitset_free(&d) == BITSET_SUCCESS && d == nullptr);
}

/* ========================================================================= *
 * 4. Differential Verification: Dynamic Table vs std::vector                *
 * ========================================================================= */

template <typename T>
void verify_dt_for_type() {
    using K = typename TypeTraits<T>::KeyType;
    const size_t N = 2500;
    auto items = generate_data<T>(N, DistKind::Random, 7777);

    typename TypeTraits<T>::DtType* T_tbl = nullptr;
    TypeTraits<T>::dt_init(&T_tbl);
    assert(T_tbl != nullptr);
    std::vector<T> vec;

    for (const auto& item : items) {
        TypeTraits<T>::dt_insert(T_tbl, item);
        vec.push_back(item);
    }
    assert(T_tbl->num == vec.size());
    for (size_t i = 0; i < N; ++i) {
        assert(exact_equal(T_tbl->table[i], vec[i]));
    }

    std::mt19937 rng(8888);
    std::vector<K> queries;
    for (int i = 0; i < 300; ++i) queries.push_back(get_key(vec[rng() % N]));
    auto extra = generate_data<T>(200, DistKind::Random, 9999);
    for (const auto& e : extra) queries.push_back(get_key(e));

    for (K q : queries) {
        size_t pos = 0;
        int ea_found = TypeTraits<T>::dt_lin(T_tbl, q, &pos);
        auto it = std::find_if(vec.begin(), vec.end(), [q](const T& x) { return get_key(x) == q; });
        int std_found = (it != vec.end()) ? 1 : 0;
        assert(ea_found == std_found);
        if (ea_found) {
            assert(pos < T_tbl->num);
            assert(get_key(T_tbl->table[pos]) == q);
        }
    }

    std::sort(vec.begin(), vec.end(), key_less<T>);
    for (K q : queries) {
        size_t pos = 0;
        int ea_found = TypeTraits<T>::dt_bin(T_tbl, q, &pos);
        auto it = std::lower_bound(vec.begin(), vec.end(), q, [](const T& x, K key) { return get_key(x) < key; });
        int std_found = (it != vec.end() && get_key(*it) == q) ? 1 : 0;
        assert(ea_found == std_found);
        if (ea_found) {
            assert(pos < T_tbl->num);
            assert(get_key(T_tbl->table[pos]) == q);
        }
    }

    std::vector<T> dt_copy(T_tbl->table, T_tbl->table + T_tbl->num);
    verify_sorted_matches_std(dt_copy, vec, false);

    auto more = generate_data<T>(50, DistKind::Reversed, 5555);
    for (const auto& m : more) {
        TypeTraits<T>::dt_insert(T_tbl, m);
        vec.push_back(m);
    }
    assert(T_tbl->is_sorted == 0);
    std::sort(vec.begin(), vec.end(), key_less<T>);
    for (const auto& m : more) {
        size_t pos = 0;
        assert(TypeTraits<T>::dt_bin(T_tbl, get_key(m), &pos) == 1);
        assert(get_key(T_tbl->table[pos]) == get_key(m));
    }
    assert(T_tbl->is_sorted == 1);

    std::vector<T> expected_stack(T_tbl->table, T_tbl->table + T_tbl->num);
    while (!expected_stack.empty()) {
        T popped{};
        TypeTraits<T>::dt_delete(T_tbl, &popped);
        assert(exact_equal(popped, expected_stack.back()));
        expected_stack.pop_back();
        assert(T_tbl->num == expected_stack.size());
    }
    assert(T_tbl->size == BASE_DT_SIZE);

    TypeTraits<T>::dt_free(&T_tbl);
    assert(T_tbl == nullptr);
}

/* ========================================================================= *
 * Runner Across All 12 Types                                                *
 * ========================================================================= */

template <typename... Ts>
void run_all_type_verifications() {
    ((verify_sort_for_type<Ts>(),
      verify_heap_for_type<Ts>(),
      verify_dt_for_type<Ts>(),
      std::cout << "[PASS] " << TypeTraits<Ts>::name()
                << " (sort vs std::stable_sort, heap vs std::priority_queue, dt vs std::vector)\n"), ...);
}

int main() {
    std::cout << "Running Differential Verification Against C++ Standard Library (CLRS API)...\n";

    verify_bitset_size<1>();
    verify_bitset_size<63>();
    verify_bitset_size<64>();
    verify_bitset_size<65>();
    verify_bitset_size<127>();
    verify_bitset_size<128>();
    verify_bitset_size<129>();
    verify_bitset_size<10000>();
    std::cout << "[PASS] bitset (vs std::bitset & boost::dynamic_bitset, sizes 1..10000 + aliasing)\n";

    run_all_type_verifications<
        uint32_t, int32_t, float, uint64_t, int64_t, double,
        RecU32, RecI32, RecF32, RecU64, RecI64, RecF64
    >();

    std::cout << "All C++ Standard Library differential verification checks passed!\n";
    return 0;
}
