cmake_minimum_required(VERSION 3.10)
project(EALib C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O3 -Wall -Wextra -flto")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -Wall -Wextra -flto")

# Find OpenMP and Boost
find_package(OpenMP REQUIRED)
find_package(Boost REQUIRED)
include_directories(${Boost_INCLUDE_DIRS})
include_directories(inc)

file(GLOB_RECURSE EALIB_SOURCES "src/*.c")
add_library(EAlib STATIC ${EALIB_SOURCES})

# Link OpenMP and libm to the library
target_link_libraries(EAlib PUBLIC OpenMP::OpenMP_C m)

# Benchmarks (with post-timing STL verification)
add_executable(test_sort test/test_sort.cpp)
target_link_libraries(test_sort EAlib)

add_executable(test_dt test/test_dt.cpp)
target_link_libraries(test_dt EAlib)

add_executable(test_bitset test/test_bitset.cpp)
target_link_libraries(test_bitset EAlib)

add_executable(test_heap test/test_heap.cpp)
target_link_libraries(test_heap EAlib)

add_executable(run_mst_bench test/test_mst.c)
target_link_libraries(run_mst_bench EAlib OpenMP::OpenMP_C m)

# Correctness & STL Differential Verification Suites
add_executable(test_correctness test/test_correctness.c)
target_link_libraries(test_correctness EAlib m)

add_executable(test_verify_std test/test_verify_std.cpp)
target_link_libraries(test_verify_std EAlib)

add_executable(test_viz test/test_viz.c)
target_link_libraries(test_viz EAlib)

add_executable(test_viz_cpp test/test_viz_cpp.cpp)
target_link_libraries(test_viz_cpp EAlib)

enable_testing()
add_test(NAME correctness COMMAND test_correctness)
add_test(NAME verify_std COMMAND test_verify_std)
add_test(NAME viz_c COMMAND test_viz)
add_test(NAME viz_cpp COMMAND test_viz_cpp)
