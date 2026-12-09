cmake_minimum_required(VERSION 3.16)

project(rank_reorder_toolchain_distance C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(JSON REQUIRED IMPORTED_TARGET json-c)

add_executable(rank-reorder-toolchain-distance
    src/main.c 
    src/distance.c 
    src/hierarchical.c 
    ../common/topology_reader.c
)

target_include_directories(rank-reorder-toolchain-distance PRIVATE 
    ../../include
)

target_compile_options(rank-reorder-toolchain-distance PRIVATE 
    -Wall 
    -Wextra 
    -Wpedantic
)

target_link_libraries(rank-reorder-toolchain-distance PRIVATE 
    PkgConfig::JSON
)
