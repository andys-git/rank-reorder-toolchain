cmake_minimum_required(VERSION 3.16)

project(rank_reorder_profiler C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(MPI REQUIRED COMPONENTS C)

add_library(rankprof SHARED src/profiler.c)

target_compile_definitions(rankprof PRIVATE 
    _POSIX_C_SOURCE=200809L
)

target_compile_options(rankprof PRIVATE 
    -Wall 
    -Wextra 
    -Wpedantic
)

target_link_libraries(rankprof PRIVATE 
    MPI::MPI_C 
    m
)

add_executable(rank-reorder-toolchain-aggregate 
    src/aggregate.c
)

target_compile_options(rank-reorder-toolchain-aggregate PRIVATE 
    -Wall 
    -Wextra 
    -Wpedantic
)
