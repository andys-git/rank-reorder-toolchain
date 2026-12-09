cmake_minimum_required(VERSION 3.16)

project(rank_reorder_julia C)

set(CMAKE_C_STANDARD 17)

find_package(MPI REQUIRED COMPONENTS C)

add_executable(rank-reorder-julia 
    main.c
)

target_link_libraries(rank-reorder-julia PRIVATE 
    MPI::MPI_C 
    m
)

target_compile_options(rank-reorder-julia PRIVATE 
    -Wall 
    -Wextra 
    -Wpedantic
)
