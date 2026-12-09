cmake_minimum_required(VERSION 3.18)

project(rank_reorder_calibration LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(MPI REQUIRED COMPONENTS C)
find_package(PkgConfig REQUIRED)
pkg_check_modules(JSONC REQUIRED IMPORTED_TARGET json-c)

add_executable(rank-reorder-toolchain-calibration 
    src/main.c 
    src/benchmarks.c 
    src/model.c 
    ../common/topology_reader.c
)

target_include_directories(rank-reorder-toolchain-calibration PRIVATE 
    ../../include src
)

target_link_libraries(rank-reorder-toolchain-calibration PRIVATE 
    MPI::MPI_C 
    PkgConfig::JSONC 
    m
)

target_compile_options(rank-reorder-toolchain-calibration PRIVATE
    -Wall 
    -Wextra 
    -Wpedantic
)
