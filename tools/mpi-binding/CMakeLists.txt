cmake_minimum_required(VERSION 3.16)

project(rank_reorder_toolchain_binding C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(MPI REQUIRED COMPONENTS C)
find_package(PkgConfig REQUIRED)
pkg_check_modules(JSON REQUIRED IMPORTED_TARGET json-c)

add_executable(rank-reorder-toolchain-binding 
    binding.c 
    ../../src/common/topology_reader.c
)

target_include_directories(rank-reorder-toolchain-binding PRIVATE 
    ../../include
)

target_compile_options(rank-reorder-toolchain-binding PRIVATE 
    -Wall 
    -Wextra 
    -Wpedantic
)

target_link_libraries(rank-reorder-toolchain-binding PRIVATE 
    MPI::MPI_C 
    PkgConfig::JSON
)
