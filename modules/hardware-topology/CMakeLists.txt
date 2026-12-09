cmake_minimum_required(VERSION 3.18)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(rrt_hardware_topology LANGUAGES C)
    set(CMAKE_C_STANDARD 17)
    set(CMAKE_C_STANDARD_REQUIRED ON)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
endif()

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
    ../../common/include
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
