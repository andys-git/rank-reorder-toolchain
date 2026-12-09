cmake_minimum_required(VERSION 3.18)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(rrt_application_profiler LANGUAGES C)
    set(CMAKE_C_STANDARD 17)
    set(CMAKE_C_STANDARD_REQUIRED ON)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
endif()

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
