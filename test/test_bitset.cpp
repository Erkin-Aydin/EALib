#include <iostream>
#include <vector>
#include <bitset>
#include <boost/dynamic_bitset.hpp>
#include <chrono>
#include <random>
#include <iomanip>
#include <algorithm>
#include <cstdlib>

#include "bitset.h"

#define UNIV_SIZE 100000000
#define NUM_QUERIES 5000000

using namespace std::chrono;

static void verify_bitset_matches_std(const struct bitset* S,
                                      const std::bitset<UNIV_SIZE>& ref,
                                      const char* stage) {
    size_t card = 0;
    if (bitset_cardinality(S, &card) != BITSET_SUCCESS || card != ref.count()) {
        std::cerr << "VERIFICATION FAILED (" << stage << "): cardinality mismatch EALib="
                  << card << " vs std::bitset=" << ref.count() << "\n";
        std::exit(1);
    }
    for (size_t i = 0; i < UNIV_SIZE; ++i) {
        int found = 0;
        bitset_search(S, i, &found);
        if ((found != 0) != ref.test(i)) {
            std::cerr << "VERIFICATION FAILED (" << stage << "): bit mismatch at index "
                      << i << "\n";
            std::exit(1);
        }
    }
}

void print_row(const char* op, double vec_time, double static_time, double boost_time, double c_time) {
    double min_time = std::min({vec_time, static_time, boost_time, c_time});
    const char* winner = (min_time == c_time) ? "EALib" :
                         (min_time == boost_time) ? "boost::dynamic_bitset" :
                         (min_time == static_time) ? "std::bitset" : "std::vector";

    std::cout << std::left << std::setw(14) << op << " | "
              << std::right << std::setw(11) << vec_time << " | "
              << std::setw(11) << static_time << " | "
              << std::setw(21) << boost_time << " | "
              << std::setw(11) << c_time << " | "
              << winner << "\n";
}

int main() {
    std::cout << "\nStarting Fixed Universe Set Benchmarks (-O3 -flto required)\n";
    std::cout << "====================================================================================================\n";
    std::cout << "    Operation  | std::vector | std::bitset | boost::dynamic_bitset |       EALib | Winner\n";
    std::cout << "----------------------------------------------------------------------------------------------------\n";

    std::vector<bool> cpp_vec1(UNIV_SIZE, false);
    std::vector<bool> cpp_vec2(UNIV_SIZE, false);
    std::vector<bool> cpp_dest(UNIV_SIZE, false);

    auto* cpp_static1 = new std::bitset<UNIV_SIZE>();
    auto* cpp_static2 = new std::bitset<UNIV_SIZE>();
    auto* cpp_static_dest = new std::bitset<UNIV_SIZE>();

    boost::dynamic_bitset<> boost_set1(UNIV_SIZE);
    boost::dynamic_bitset<> boost_set2(UNIV_SIZE);
    boost::dynamic_bitset<> boost_dest(UNIV_SIZE);

    struct bitset *c_set1 = nullptr, *c_set2 = nullptr, *c_dest = nullptr;
    bitset_init(&c_set1, UNIV_SIZE);
    bitset_init(&c_set2, UNIV_SIZE);
    bitset_init(&c_dest, UNIV_SIZE);

    std::mt19937 gen(42);
    std::uniform_int_distribution<size_t> dist(0, UNIV_SIZE - 1);
    std::vector<size_t> random_indices(NUM_QUERIES);
    for (size_t i = 0; i < NUM_QUERIES; ++i) random_indices[i] = dist(gen);

    // ==========================================
    // BENCHMARK 1: Bulk Insert (INSERT)
    // ==========================================
    auto start = high_resolution_clock::now();
    for (size_t i = 0; i < NUM_QUERIES; ++i) cpp_vec1[random_indices[i]] = true;
    auto end = high_resolution_clock::now();
    double vec_insert = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    for (size_t i = 0; i < NUM_QUERIES; ++i) (*cpp_static1)[random_indices[i]] = true;
    end = high_resolution_clock::now();
    double static_insert = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    for (size_t i = 0; i < NUM_QUERIES; ++i) boost_set1[random_indices[i]] = true;
    end = high_resolution_clock::now();
    double boost_insert = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    for (size_t i = 0; i < NUM_QUERIES; ++i) bitset_insert(c_set1, random_indices[i]);
    end = high_resolution_clock::now();
    double c_insert = duration_cast<microseconds>(end - start).count();

    verify_bitset_matches_std(c_set1, *cpp_static1, "Insert x5M");
    print_row("Insert x5M", vec_insert, static_insert, boost_insert, c_insert);

    for (size_t i = 0; i < NUM_QUERIES; ++i) {
        size_t idx = dist(gen);
        cpp_vec2[idx] = true;
        (*cpp_static2)[idx] = true;
        boost_set2[idx] = true;
        bitset_insert(c_set2, idx);
    }

    // ==========================================
    // BENCHMARK 2: Point Queries (SEARCH)
    // ==========================================
    size_t vec_hits = 0, static_hits = 0, boost_hits = 0, c_hits = 0;
    start = high_resolution_clock::now();
    for (size_t i = 0; i < NUM_QUERIES; ++i) vec_hits += cpp_vec1[random_indices[i]];
    end = high_resolution_clock::now();
    double vec_query = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    for (size_t i = 0; i < NUM_QUERIES; ++i) static_hits += (*cpp_static1)[random_indices[i]];
    end = high_resolution_clock::now();
    double static_query = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    for (size_t i = 0; i < NUM_QUERIES; ++i) boost_hits += boost_set1[random_indices[i]];
    end = high_resolution_clock::now();
    double boost_query = duration_cast<microseconds>(end - start).count();

    int found = 0;
    start = high_resolution_clock::now();
    for (size_t i = 0; i < NUM_QUERIES; ++i) {
        bitset_search(c_set1, random_indices[i], &found);
        c_hits += static_cast<size_t>(found);
    }
    end = high_resolution_clock::now();
    double c_query = duration_cast<microseconds>(end - start).count();

    if (c_hits != static_hits || c_hits != vec_hits || c_hits != boost_hits) {
        std::cerr << "VERIFICATION FAILED (Search x5M): hits mismatch\n";
        return 1;
    }
    print_row("Search x5M", vec_query, static_query, boost_query, c_query);

    // ==========================================
    // BENCHMARK 3: Intersection
    // ==========================================
    start = high_resolution_clock::now();
    for (size_t i = 0; i < UNIV_SIZE; ++i) cpp_dest[i] = cpp_vec1[i] && cpp_vec2[i];
    end = high_resolution_clock::now();
    double vec_intersect = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    *cpp_static_dest = *cpp_static1;
    *cpp_static_dest &= *cpp_static2;
    end = high_resolution_clock::now();
    double static_intersect = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    boost_dest = boost_set1;
    boost_dest &= boost_set2;
    end = high_resolution_clock::now();
    double boost_intersect = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    bitset_intersect(c_dest, c_set1, c_set2);
    end = high_resolution_clock::now();
    double c_intersect = duration_cast<microseconds>(end - start).count();

    verify_bitset_matches_std(c_dest, *cpp_static_dest, "Intersection");
    print_row("Intersection", vec_intersect, static_intersect, boost_intersect, c_intersect);

    // ==========================================
    // BENCHMARK 4: Union
    // ==========================================
    start = high_resolution_clock::now();
    for (size_t i = 0; i < UNIV_SIZE; ++i) cpp_dest[i] = cpp_vec1[i] || cpp_vec2[i];
    end = high_resolution_clock::now();
    double vec_union = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    *cpp_static_dest = *cpp_static1;
    *cpp_static_dest |= *cpp_static2;
    end = high_resolution_clock::now();
    double static_union = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    boost_dest = boost_set1;
    boost_dest |= boost_set2;
    end = high_resolution_clock::now();
    double boost_union = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    bitset_union(c_dest, c_set1, c_set2);
    end = high_resolution_clock::now();
    double c_union = duration_cast<microseconds>(end - start).count();

    verify_bitset_matches_std(c_dest, *cpp_static_dest, "Union");
    print_row("Union", vec_union, static_union, boost_union, c_union);

    // ==========================================
    // BENCHMARK 5: Difference
    // ==========================================
    start = high_resolution_clock::now();
    for (size_t i = 0; i < UNIV_SIZE; ++i) cpp_dest[i] = cpp_vec1[i] && !cpp_vec2[i];
    end = high_resolution_clock::now();
    double vec_diff = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    *cpp_static_dest = *cpp_static2;
    cpp_static_dest->flip();
    *cpp_static_dest &= *cpp_static1;
    end = high_resolution_clock::now();
    double static_diff = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    boost_dest = boost_set2;
    boost_dest.flip();
    boost_dest &= boost_set1;
    end = high_resolution_clock::now();
    double boost_diff = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    bitset_difference(c_dest, c_set1, c_set2);
    end = high_resolution_clock::now();
    double c_diff = duration_cast<microseconds>(end - start).count();

    verify_bitset_matches_std(c_dest, *cpp_static_dest, "Difference");
    print_row("Difference", vec_diff, static_diff, boost_diff, c_diff);

    // ==========================================
    // BENCHMARK 6: Cardinality
    // ==========================================
    start = high_resolution_clock::now();
    size_t vec_pop = static_cast<size_t>(std::count(cpp_vec1.begin(), cpp_vec1.end(), true));
    end = high_resolution_clock::now();
    double vec_pop_time = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    size_t static_pop = cpp_static1->count();
    end = high_resolution_clock::now();
    double static_pop_time = duration_cast<microseconds>(end - start).count();

    start = high_resolution_clock::now();
    size_t boost_pop = boost_set1.count();
    end = high_resolution_clock::now();
    double boost_pop_time = duration_cast<microseconds>(end - start).count();

    size_t c_pop = 0;
    start = high_resolution_clock::now();
    bitset_cardinality(c_set1, &c_pop);
    end = high_resolution_clock::now();
    double c_pop_time = duration_cast<microseconds>(end - start).count();

    if (c_pop != static_pop || c_pop != vec_pop || c_pop != boost_pop) {
        std::cerr << "VERIFICATION FAILED (Cardinality): EALib=" << c_pop
                  << " vs std::bitset=" << static_pop << "\n";
        return 1;
    }
    print_row("Cardinality", vec_pop_time, static_pop_time, boost_pop_time, c_pop_time);

    std::cout << "====================================================================================================\n";
    std::cout << "[VERIFIED] Bit-for-bit equality with std::bitset across all " << UNIV_SIZE << " bits and all operations.\n\n";

    delete cpp_static1;
    delete cpp_static2;
    delete cpp_static_dest;
    bitset_free(&c_set1);
    bitset_free(&c_set2);
    bitset_free(&c_dest);

    return 0;
}
