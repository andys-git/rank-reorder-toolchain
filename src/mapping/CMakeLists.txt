cmake_minimum_required(VERSION 3.16)

project(rank_reorder_mapping C)

set(CMAKE_C_STANDARD 17)

add_executable(rank-reorder-toolchain-map 
    main.c
)

target_link_libraries(rank-reorder-toolchain-map PRIVATE 
    m
)

target_compile_options(rank-reorder-toolchain-map PRIVATE 
    -Wall 
    -Wextra 
    -Wpedantic
)
