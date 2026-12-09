
cmake_minimum_required(VERSION 3.16)

project(rank-reorder-toolchain-topology LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Find dependencies
find_package(PkgConfig REQUIRED)
pkg_check_modules(HWLOC REQUIRED IMPORTED_TARGET hwloc>=2.0)
pkg_check_modules(JSON REQUIRED IMPORTED_TARGET json-c)

# Define executable
add_executable(rank-reorder-toolchain-topology
    src/main.c
    src/discovery.c
    src/hwloc_discovery.c
    src/slurm_discovery.c
    src/topology.c
)

# Configure executable
target_include_directories(rank-reorder-toolchain-topology PRIVATE 
    ../../include
)

target_compile_definitions(rank-reorder-toolchain-topology PRIVATE
    _POSIX_C_SOURCE=200809L
    _GNU_SOURCE
)

target_compile_options(rank-reorder-toolchain-topology PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

# Link dependencies
target_link_libraries(rank-reorder-toolchain-topology PRIVATE
    PkgConfig::HWLOC
    PkgConfig::JSON
)
