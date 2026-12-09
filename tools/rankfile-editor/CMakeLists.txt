cmake_minimum_required(VERSION 3.18)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(rrt_rankfile_editor LANGUAGES C)
    set(CMAKE_C_STANDARD 17)
    set(CMAKE_C_STANDARD_REQUIRED ON)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
endif()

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
