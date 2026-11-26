#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <queue>
#include <random>
#include <type_traits>
#include <vector>

#include "heap.h"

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
struct MinKeyCmp {
    bool operator()(const T& a, const T& b) const { return get_key(a) > get_key(b); }
};

template <typename T> struct HeapTraits;

#define BIND_HEAP_TRAITS(TYPE, HEAP_T, SUFFIX) \
template <> struct HeapTraits<TYPE> { \
    using HeapType = HEAP_T; \
    static const char* name() { return #HEAP_T; } \
    static HeapType* init(size_t c, int m) { return heap_init_##SUFFIX(c, m); } \
    static HeapType* build(const TYPE* A, size_t n, int m) { return build_heap_##SUFFIX(A, n, m); } \
    static void free_h(HeapType* A) { heap_free_##SUFFIX(A); } \
    static int insert(HeapType* A, TYPE v) { return heap_insert_##SUFFIX(A, v); } \
    static int extract(HeapType* A, TYPE* o) { return heap_extract_##SUFFIX(A, o); } \
};

BIND_HEAP_TRAITS(uint32_t, HeapU32,    u32)
BIND_HEAP_TRAITS(int32_t,  HeapI32,    i32)
BIND_HEAP_TRAITS(float,    HeapF32,    f32)
BIND_HEAP_TRAITS(uint64_t, HeapU64,    u64)
BIND_HEAP_TRAITS(int64_t,  HeapI64,    i64)
BIND_HEAP_TRAITS(double,   HeapF64,    f64)
BIND_HEAP_TRAITS(RecU32,   HeapRecU32, recu32)
BIND_HEAP_TRAITS(RecI32,   HeapRecI32, reci32)
BIND_HEAP_TRAITS(RecF32,   HeapRecF32, recf32)
BIND_HEAP_TRAITS(RecU64,   HeapRecU64, recu64)
BIND_HEAP_TRAITS(RecI64,   HeapRecI64, reci64)
BIND_HEAP_TRAITS(RecF64,   HeapRecF64, recf64)

template <typename T>
void run_heap_benchmark(size_t n) {
    std::cout << "\n=========================================================================================\n";
    std::cout << "  TYPE: " << std::setw(15) << std::left << HeapTraits<T>::name()
              << " | Min-Heap Times in Microseconds (us) for " << n << " elements\n";
    std::cout << "=========================================================================================\n";
    std::cout << std::right << std::setw(17) << "Operation" << " | "
              << std::setw(18) << "std::priority_queue" << " | "
              << std::setw(15) << "EALib Heap" << " | "
              << "Winner\n";
    std::cout << "-----------------------------------------------------------------------------------------\n";

    std::vector<T> data(n);
    std::mt19937 g(1337);
    if constexpr (std::is_same_v<T, int32_t> || std::is_same_v<T, uint32_t> ||
                  std::is_same_v<T, int64_t> || std::is_same_v<T, uint64_t>) {
        std::uniform_int_distribution<int32_t> dist(1, 10000000);
        for (auto& x : data) x = static_cast<T>(dist(g));
    } else if constexpr (std::is_same_v<T, float> || std::is_same_v<T, double>) {
        std::uniform_real_distribution<double> dist(-1000000.0, 1000000.0);
        for (auto& x : data) x = static_cast<T>(dist(g));
    } else {
        std::uniform_int_distribution<int32_t> dist(1, 10000000);
        for (size_t i = 0; i < n; ++i) {
            data[i].key = static_cast<decltype(data[i].key)>(dist(g));
            data[i].data = reinterpret_cast<void*>(static_cast<uintptr_t>(i));
        }
    }

    using PQ = std::priority_queue<T, std::vector<T>, MinKeyCmp<T>>;

    // 1. MIN-HEAP-INSERT (Bulk)
    auto t0 = std::chrono::high_resolution_clock::now();
    PQ pq_ins;
    for (size_t i = 0; i < n; ++i) pq_ins.push(data[i]);
    auto t1 = std::chrono::high_resolution_clock::now();
    double std_ins_us = std::chrono::duration<double, std::micro>(t1 - t0).count();

    t0 = std::chrono::high_resolution_clock::now();
    auto* ea_ins = HeapTraits<T>::init(16, 1);
    for (size_t i = 0; i < n; ++i) HeapTraits<T>::insert(ea_ins, data[i]);
    t1 = std::chrono::high_resolution_clock::now();
    double ea_ins_us = std::chrono::duration<double, std::micro>(t1 - t0).count();

    // 2. HEAP-EXTRACT-MIN (All)
    std::vector<T> std_out(n), ea_out(n);
    t0 = std::chrono::high_resolution_clock::now();
    for (size_t i = 0; i < n; ++i) {
        std_out[i] = pq_ins.top();
        pq_ins.pop();
    }
    t1 = std::chrono::high_resolution_clock::now();
    double std_ext_us = std::chrono::duration<double, std::micro>(t1 - t0).count();

    t0 = std::chrono::high_resolution_clock::now();
    for (size_t i = 0; i < n; ++i) {
        HeapTraits<T>::extract(ea_ins, &ea_out[i]);
    }
    t1 = std::chrono::high_resolution_clock::now();
    double ea_ext_us = std::chrono::duration<double, std::micro>(t1 - t0).count();
    HeapTraits<T>::free_h(ea_ins);

    for (size_t i = 0; i < n; ++i) {
        if (get_key(ea_out[i]) != get_key(std_out[i])) {
            std::cerr << "VERIFICATION FAILED (insert/extract) for " << HeapTraits<T>::name()
                      << " at index " << i << "\n";
            std::exit(1);
        }
    }

    // 3. BUILD-MIN-HEAP (O(N))
    t0 = std::chrono::high_resolution_clock::now();
    PQ pq_h(data.begin(), data.end());
    t1 = std::chrono::high_resolution_clock::now();
    double std_build_us = std::chrono::duration<double, std::micro>(t1 - t0).count();

    t0 = std::chrono::high_resolution_clock::now();
    auto* ea_h = HeapTraits<T>::build(data.data(), n, 1);
    t1 = std::chrono::high_resolution_clock::now();
    double ea_build_us = std::chrono::duration<double, std::micro>(t1 - t0).count();

    for (size_t i = 0; i < n; ++i) {
        T val{};
        assert(HeapTraits<T>::extract(ea_h, &val) == 1);
        if (get_key(val) != get_key(pq_h.top())) {
            std::cerr << "VERIFICATION FAILED (build_heap) for " << HeapTraits<T>::name()
                      << " at index " << i << "\n";
            std::exit(1);
        }
        pq_h.pop();
    }
    HeapTraits<T>::free_h(ea_h);

    auto print_row = [](const char* op, double s_us, double e_us) {
        std::cout << std::fixed << std::setprecision(2)
                  << std::setw(17) << op << " | "
                  << std::setw(18) << s_us << " | "
                  << std::setw(15) << e_us << " | "
                  << (s_us < e_us ? "std::priority_queue" : "EALib Heap") << "\n";
    };

    print_row("Insert (Bulk)", std_ins_us, ea_ins_us);
    print_row("Build-Heap", std_build_us, ea_build_us);
    print_row("Extract (All)", std_ext_us, ea_ext_us);
    std::cout << "  [VERIFIED] Exact key match with std::priority_queue on all " << n << " elements\n";
}

int main() {
    std::cout << "\nStarting Binary Heap Benchmarks + Verification (-O3 -flto required)\n";
    const size_t N = 500000;

    run_heap_benchmark<uint32_t>(N);
    run_heap_benchmark<int32_t>(N);
    run_heap_benchmark<float>(N);
    run_heap_benchmark<uint64_t>(N);
    run_heap_benchmark<int64_t>(N);
    run_heap_benchmark<double>(N);

    run_heap_benchmark<RecU32>(N);
    run_heap_benchmark<RecI32>(N);
    run_heap_benchmark<RecF32>(N);
    run_heap_benchmark<RecU64>(N);
    run_heap_benchmark<RecI64>(N);
    run_heap_benchmark<RecF64>(N);

    std::cout << "\nHeap Benchmarks & Verification Complete.\n";
    return 0;
}
