cmake_minimum_required(VERSION 3.16)

project(rank_reorder_placement C)

set(CMAKE_C_STANDARD 17)

find_package(PkgConfig REQUIRED)
pkg_check_modules(JSON REQUIRED IMPORTED_TARGET json-c)

add_executable(rank-reorder-toolchain-rankfile 
    main.c
)

target_link_libraries(rank-reorder-toolchain-rankfile PRIVATE 
    PkgConfig::JSON
)

target_compile_options(rank-reorder-toolchain-rankfile PRIVATE 
    -Wall 
    -Wextra 
    -Wpedantic
)
