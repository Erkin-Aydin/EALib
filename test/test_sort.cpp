#include <iostream>
#include <vector>
#include <algorithm>
#include <chrono>
#include <random>
#include <iomanip>
#include <cstdlib>
#include <type_traits>
#include <cstdint>
#include <string>

#include "sort.h"

// =========================================================================
// 1. Overloads for std::sort & Verification (Structs are defined in record.h)
// =========================================================================
bool operator<(const RecU32& a, const RecU32& b) { return a.key < b.key; }
bool operator<(const RecI32& a, const RecI32& b) { return a.key < b.key; }
bool operator<(const RecF32& a, const RecF32& b) { return a.key < b.key; }
bool operator<(const RecU64& a, const RecU64& b) { return a.key < b.key; }
bool operator<(const RecI64& a, const RecI64& b) { return a.key < b.key; }
bool operator<(const RecF64& a, const RecF64& b) { return a.key < b.key; }

template <typename T> struct IsRec : std::false_type {};
template <> struct IsRec<RecU32> : std::true_type {};
template <> struct IsRec<RecI32> : std::true_type {};
template <> struct IsRec<RecF32> : std::true_type {};
template <> struct IsRec<RecU64> : std::true_type {};
template <> struct IsRec<RecI64> : std::true_type {};
template <> struct IsRec<RecF64> : std::true_type {};

template <typename T>
bool verify_sort_output(const std::vector<T>& actual,
                        const std::vector<T>& expected_stable,
                        bool check_stability,
                        const char* algo_name) {
    if (actual.size() != expected_stable.size()) {
        std::cerr << algo_name << " failed: size mismatch!\n";
        return false;
    }
    for (size_t i = 0; i < actual.size(); ++i) {
        if constexpr (IsRec<T>::value) {
            if (actual[i].key != expected_stable[i].key) {
                std::cerr << algo_name << " failed: key mismatch at index " << i << "!\n";
                return false;
            }
            if (check_stability && actual[i].data != expected_stable[i].data) {
                std::cerr << algo_name << " failed: stability/payload mismatch at index " << i << "!\n";
                return false;
            }
        } else {
            if (actual[i] != expected_stable[i]) {
                std::cerr << algo_name << " failed: element mismatch at index " << i << "!\n";
                return false;
            }
        }
    }
    if constexpr (IsRec<T>::value) {
        if (!check_stability) {
            auto pair_cmp = [](const T& a, const T& b) {
                if (a.key != b.key) return a.key < b.key;
                return reinterpret_cast<uintptr_t>(a.data) < reinterpret_cast<uintptr_t>(b.data);
            };
            std::vector<T> a_copy = actual;
            std::vector<T> e_copy = expected_stable;
            std::sort(a_copy.begin(), a_copy.end(), pair_cmp);
            std::sort(e_copy.begin(), e_copy.end(), pair_cmp);
            for (size_t i = 0; i < a_copy.size(); ++i) {
                if (a_copy[i].key != e_copy[i].key || a_copy[i].data != e_copy[i].data) {
                    std::cerr << algo_name << " failed: (key, data) multiset mismatch!\n";
                    return false;
                }
            }
        }
    }
    return true;
}

// =========================================================================
// 2. C-Style Comparators (Required specifically for benchmarking C qsort)
// =========================================================================
int comp_u32(const void* a, const void* b)    { uint32_t A = *(const uint32_t*)a; uint32_t B = *(const uint32_t*)b; return (A > B) - (A < B); }
int comp_int(const void* a, const void* b)    { int32_t A = *(const int32_t*)a; int32_t B = *(const int32_t*)b; return (A > B) - (A < B); }
int comp_float(const void* a, const void* b)  { float A = *(const float*)a; float B = *(const float*)b; return (A > B) - (A < B); }
int comp_u64(const void* a, const void* b)    { uint64_t A = *(const uint64_t*)a; uint64_t B = *(const uint64_t*)b; return (A > B) - (A < B); }
int comp_i64(const void* a, const void* b)    { int64_t A = *(const int64_t*)a; int64_t B = *(const int64_t*)b; return (A > B) - (A < B); }
int comp_double(const void* a, const void* b) { double A = *(const double*)a; double B = *(const double*)b; return (A > B) - (A < B); }

int comp_recu32(const void* a, const void* b) { auto A = ((const RecU32*)a)->key; auto B = ((const RecU32*)b)->key; return (A > B) - (A < B); }
int comp_reci32(const void* a, const void* b) { auto A = ((const RecI32*)a)->key; auto B = ((const RecI32*)b)->key; return (A > B) - (A < B); }
int comp_recf32(const void* a, const void* b) { auto A = ((const RecF32*)a)->key; auto B = ((const RecF32*)b)->key; return (A > B) - (A < B); }
int comp_recu64(const void* a, const void* b) { auto A = ((const RecU64*)a)->key; auto B = ((const RecU64*)b)->key; return (A > B) - (A < B); }
int comp_reci64(const void* a, const void* b) { auto A = ((const RecI64*)a)->key; auto B = ((const RecI64*)b)->key; return (A > B) - (A < B); }
int comp_recf64(const void* a, const void* b) { auto A = ((const RecF64*)a)->key; auto B = ((const RecF64*)b)->key; return (A > B) - (A < B); }

// =========================================================================
// 3. Type Traits Helper
// =========================================================================
template<typename T> struct SortTraits;

template<> struct SortTraits<uint32_t> { static auto get_comp() { return comp_u32; } static const char* name() { return "uint32_t"; } };
template<> struct SortTraits<int32_t>  { static auto get_comp() { return comp_int; } static const char* name() { return "int32_t"; } };
template<> struct SortTraits<float>    { static auto get_comp() { return comp_float; } static const char* name() { return "float"; } };
template<> struct SortTraits<uint64_t> { static auto get_comp() { return comp_u64; } static const char* name() { return "uint64_t"; } };
template<> struct SortTraits<int64_t>  { static auto get_comp() { return comp_i64; } static const char* name() { return "int64_t"; } };
template<> struct SortTraits<double>   { static auto get_comp() { return comp_double; } static const char* name() { return "double"; } };

template<> struct SortTraits<RecU32> { static auto get_comp() { return comp_recu32; } static const char* name() { return "Struct (U32)"; } };
template<> struct SortTraits<RecI32> { static auto get_comp() { return comp_reci32; } static const char* name() { return "Struct (I32)"; } };
template<> struct SortTraits<RecF32> { static auto get_comp() { return comp_recf32; } static const char* name() { return "Struct (F32)"; } };
template<> struct SortTraits<RecU64> { static auto get_comp() { return comp_recu64; } static const char* name() { return "Struct (U64)"; } };
template<> struct SortTraits<RecI64> { static auto get_comp() { return comp_reci64; } static const char* name() { return "Struct (I64)"; } };
template<> struct SortTraits<RecF64> { static auto get_comp() { return comp_recf64; } static const char* name() { return "Struct (F64)"; } };

// =========================================================================
// 4. The Universal Benchmark + STL Verification Template (CLRS API)
// =========================================================================
template<typename T>
void run_type_benchmark(size_t size, bool print_header = false) {
    if (print_header) {
        std::cout << "\n====================================================================================================================================\n";
        std::cout << "  TYPE: " << std::setw(15) << std::left << SortTraits<T>::name()
                  << " | Avg times over 15 runs (5 warmup) in Microseconds (us)\n";
        std::cout << "====================================================================================================================================\n";
        std::cout << std::right;
        std::cout << std::setw(10) << "Elements" << " | "
                  << std::setw(11) << "C qsort" << " | "
                  << std::setw(11) << "std::sort" << " | "
                  << std::setw(11) << "RadixSort" << " | "
                  << std::setw(11) << "BlockIntro" << " | "
                  << std::setw(11) << "Heapsort" << " | "
                  << std::setw(11) << "Insertion" << " | "
                  << "Ranking (Fastest -> Slowest)\n";
        std::cout << "------------------------------------------------------------------------------------------------------------------------------------\n";
    }

    std::vector<T> original(size);
    std::mt19937 g(1337);

    if constexpr (std::is_same_v<T, uint32_t>) {
        std::uniform_int_distribution<uint32_t> dist(0, 2000000);
        for (auto& x : original) x = dist(g);
    }
    else if constexpr (std::is_same_v<T, int32_t>) {
        std::uniform_int_distribution<int32_t> dist(-1000000, 1000000);
        for (auto& x : original) x = dist(g);
    }
    else if constexpr (std::is_same_v<T, float> || std::is_same_v<T, double>) {
        std::uniform_real_distribution<T> dist(-1000.0, 1000.0);
        for (auto& x : original) x = dist(g);
    }
    else if constexpr (std::is_same_v<T, uint64_t>) {
        std::uniform_int_distribution<uint64_t> dist(0, 2000000000ULL);
        for (auto& x : original) x = dist(g);
    }
    else if constexpr (std::is_same_v<T, int64_t>) {
        std::uniform_int_distribution<int64_t> dist(-1000000000LL, 1000000000LL);
        for (auto& x : original) x = dist(g);
    }
    else if constexpr (std::is_same_v<T, RecU32>) {
        std::uniform_int_distribution<uint32_t> dist(0, 2000000);
        for (size_t i = 0; i < size; ++i) { original[i].key = dist(g); original[i].data = (void*)(uintptr_t)i; }
    }
    else if constexpr (std::is_same_v<T, RecI32>) {
        std::uniform_int_distribution<int32_t> dist(-1000000, 1000000);
        for (size_t i = 0; i < size; ++i) { original[i].key = dist(g); original[i].data = (void*)(uintptr_t)i; }
    }
    else if constexpr (std::is_same_v<T, RecF32>) {
        std::uniform_real_distribution<float> dist(-1000.0f, 1000.0f);
        for (size_t i = 0; i < size; ++i) { original[i].key = dist(g); original[i].data = (void*)(uintptr_t)i; }
    }
    else if constexpr (std::is_same_v<T, RecU64>) {
        std::uniform_int_distribution<uint64_t> dist(0, 2000000000ULL);
        for (size_t i = 0; i < size; ++i) { original[i].key = dist(g); original[i].data = (void*)(uintptr_t)i; }
    }
    else if constexpr (std::is_same_v<T, RecI64>) {
        std::uniform_int_distribution<int64_t> dist(-1000000000LL, 1000000000LL);
        for (size_t i = 0; i < size; ++i) { original[i].key = dist(g); original[i].data = (void*)(uintptr_t)i; }
    }
    else if constexpr (std::is_same_v<T, RecF64>) {
        std::uniform_real_distribution<double> dist(-1000.0, 1000.0);
        for (size_t i = 0; i < size; ++i) { original[i].key = dist(g); original[i].data = (void*)(uintptr_t)i; }
    }

    std::vector<T> expected_stable = original;
    std::stable_sort(expected_stable.begin(), expected_stable.end());

    const int TOTAL_RUNS = 15;
    const int WARMUP_RUNS = 5;
    const int MEASURE_RUNS = TOTAL_RUNS - WARMUP_RUNS;

    double q_total = 0, std_total = 0, radix_total = 0, quick_total = 0, heap_total = 0, ins_total = 0;
    std::vector<T> work_array(size);

    for (int iter = 0; iter < TOTAL_RUNS; ++iter) {

        // 1. C qsort
        std::copy(original.begin(), original.end(), work_array.begin());
        auto start_q = std::chrono::high_resolution_clock::now();
        std::qsort(work_array.data(), size, sizeof(T), SortTraits<T>::get_comp());
        auto end_q = std::chrono::high_resolution_clock::now();
        if (iter >= WARMUP_RUNS) q_total += std::chrono::duration<double, std::micro>(end_q - start_q).count();

        // 2. C++ std::sort
        std::copy(original.begin(), original.end(), work_array.begin());
        auto start_std = std::chrono::high_resolution_clock::now();
        std::sort(work_array.begin(), work_array.end());
        auto end_std = std::chrono::high_resolution_clock::now();
        if (iter >= WARMUP_RUNS) std_total += std::chrono::duration<double, std::micro>(end_std - start_std).count();

        // 3. RADIX-SORT
        std::copy(original.begin(), original.end(), work_array.begin());
        auto start_radix = std::chrono::high_resolution_clock::now();
        if constexpr (std::is_same_v<T, uint32_t>)      radix_sort_uint32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, int32_t>)  radix_sort_int32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, float>)    radix_sort_float(work_array.data(), size);
        else if constexpr (std::is_same_v<T, uint64_t>) radix_sort_uint64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, int64_t>)  radix_sort_int64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, double>)   radix_sort_double(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecU32>)   radix_sort_recu32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecI32>)   radix_sort_reci32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecF32>)   radix_sort_recf32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecU64>)   radix_sort_recu64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecI64>)   radix_sort_reci64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecF64>)   radix_sort_recf64(work_array.data(), size);
        auto end_radix = std::chrono::high_resolution_clock::now();
        if (iter >= WARMUP_RUNS) radix_total += std::chrono::duration<double, std::micro>(end_radix - start_radix).count();
        if (iter == TOTAL_RUNS - 1 && !verify_sort_output(work_array, expected_stable, size >= 1024, "RadixSort")) std::exit(1);

        // 4. BLOCK-INTROSORT
        std::copy(original.begin(), original.end(), work_array.begin());
        auto start_intro = std::chrono::high_resolution_clock::now();
        if constexpr (std::is_same_v<T, uint32_t>)      block_introsort_uint32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, int32_t>)  block_introsort_int32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, float>)    block_introsort_float(work_array.data(), size);
        else if constexpr (std::is_same_v<T, uint64_t>) block_introsort_uint64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, int64_t>)  block_introsort_int64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, double>)   block_introsort_double(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecU32>)   block_introsort_recu32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecI32>)   block_introsort_reci32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecF32>)   block_introsort_recf32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecU64>)   block_introsort_recu64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecI64>)   block_introsort_reci64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecF64>)   block_introsort_recf64(work_array.data(), size);
        auto end_intro = std::chrono::high_resolution_clock::now();
        if (iter >= WARMUP_RUNS) quick_total += std::chrono::duration<double, std::micro>(end_intro - start_intro).count();
        if (iter == TOTAL_RUNS - 1 && !verify_sort_output(work_array, expected_stable, false, "BlockIntro")) std::exit(1);

        // 5. HEAPSORT
        std::copy(original.begin(), original.end(), work_array.begin());
        auto start_heap = std::chrono::high_resolution_clock::now();
        if constexpr (std::is_same_v<T, uint32_t>)      heapsort_uint32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, int32_t>)  heapsort_int32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, float>)    heapsort_float(work_array.data(), size);
        else if constexpr (std::is_same_v<T, uint64_t>) heapsort_uint64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, int64_t>)  heapsort_int64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, double>)   heapsort_double(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecU32>)   heapsort_recu32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecI32>)   heapsort_reci32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecF32>)   heapsort_recf32(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecU64>)   heapsort_recu64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecI64>)   heapsort_reci64(work_array.data(), size);
        else if constexpr (std::is_same_v<T, RecF64>)   heapsort_recf64(work_array.data(), size);
        auto end_heap = std::chrono::high_resolution_clock::now();
        if (iter >= WARMUP_RUNS) heap_total += std::chrono::duration<double, std::micro>(end_heap - start_heap).count();
        if (iter == TOTAL_RUNS - 1 && !verify_sort_output(work_array, expected_stable, false, "Heapsort")) std::exit(1);

        // 6. INSERTION-SORT (capped at 100,000 items)
        if (size <= 100000) {
            std::copy(original.begin(), original.end(), work_array.begin());
            auto start_ins = std::chrono::high_resolution_clock::now();
            if constexpr (std::is_same_v<T, uint32_t>)      insertion_sort_uint32(work_array.data(), size);
            else if constexpr (std::is_same_v<T, int32_t>)  insertion_sort_int32(work_array.data(), size);
            else if constexpr (std::is_same_v<T, float>)    insertion_sort_float(work_array.data(), size);
            else if constexpr (std::is_same_v<T, uint64_t>) insertion_sort_uint64(work_array.data(), size);
            else if constexpr (std::is_same_v<T, int64_t>)  insertion_sort_int64(work_array.data(), size);
            else if constexpr (std::is_same_v<T, double>)   insertion_sort_double(work_array.data(), size);
            else if constexpr (std::is_same_v<T, RecU32>)   insertion_sort_recu32(work_array.data(), size);
            else if constexpr (std::is_same_v<T, RecI32>)   insertion_sort_reci32(work_array.data(), size);
            else if constexpr (std::is_same_v<T, RecF32>)   insertion_sort_recf32(work_array.data(), size);
            else if constexpr (std::is_same_v<T, RecU64>)   insertion_sort_recu64(work_array.data(), size);
            else if constexpr (std::is_same_v<T, RecI64>)   insertion_sort_reci64(work_array.data(), size);
            else if constexpr (std::is_same_v<T, RecF64>)   insertion_sort_recf64(work_array.data(), size);
            auto end_ins = std::chrono::high_resolution_clock::now();
            if (iter >= WARMUP_RUNS) ins_total += std::chrono::duration<double, std::micro>(end_ins - start_ins).count();
            if (iter == TOTAL_RUNS - 1 && !verify_sort_output(work_array, expected_stable, true, "InsertionSort")) std::exit(1);
        }
    }

    double q_us = q_total / MEASURE_RUNS;
    double std_us = std_total / MEASURE_RUNS;
    double radix_us = radix_total / MEASURE_RUNS;
    double quick_us = quick_total / MEASURE_RUNS;
    double heap_us = heap_total / MEASURE_RUNS;
    double ins_us = size <= 100000 ? (ins_total / MEASURE_RUNS) : 0.0;

    std::vector<std::pair<double, std::string>> rankings;
    rankings.push_back({q_us, "qsort"});
    rankings.push_back({std_us, "std"});
    rankings.push_back({radix_us, "Radix"});
    rankings.push_back({quick_us, "BlockIntro"});
    rankings.push_back({heap_us, "Heap"});
    if (size <= 100000) rankings.push_back({ins_us, "Insert"});

    std::sort(rankings.begin(), rankings.end());

    std::string ranking_str;
    for (size_t i = 0; i < rankings.size(); ++i) {
        ranking_str += rankings[i].second;
        if (i < rankings.size() - 1) ranking_str += " < ";
    }

    std::cout << std::fixed << std::setprecision(2);
    std::cout << std::setw(10) << size << " | "
              << std::setw(11) << q_us << " | "
              << std::setw(11) << std_us << " | "
              << std::setw(11) << radix_us << " | "
              << std::setw(11) << quick_us << " | "
              << std::setw(11) << heap_us << " | ";

    if (size <= 100000) std::cout << std::setw(11) << ins_us << " | ";
    else std::cout << std::setw(11) << "Skipped" << " | ";

    std::cout << ranking_str << "\n";
}

int main() {
    std::cout << "\nStarting Multi-Algorithm Benchmark + STL Verification (CLRS API)\n";

    std::vector<size_t> sizes = {10, 100, 1000, 10000, 100000, 1000000};

    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<uint32_t>(sizes[i], i == 0);
    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<int32_t>(sizes[i], i == 0);
    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<float>(sizes[i], i == 0);
    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<uint64_t>(sizes[i], i == 0);
    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<int64_t>(sizes[i], i == 0);
    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<double>(sizes[i], i == 0);

    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<RecU32>(sizes[i], i == 0);
    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<RecI32>(sizes[i], i == 0);
    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<RecF32>(sizes[i], i == 0);
    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<RecU64>(sizes[i], i == 0);
    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<RecI64>(sizes[i], i == 0);
    for (size_t i = 0; i < sizes.size(); ++i) run_type_benchmark<RecF64>(sizes[i], i == 0);

    std::cout << "\nBenchmark & STL Verification Complete (all 12 types matched std::stable_sort).\n";
    return 0;
}
