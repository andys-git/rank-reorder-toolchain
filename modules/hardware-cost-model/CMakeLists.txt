cmake_minimum_required(VERSION 3.18)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(rrt_hardware_cost_model LANGUAGES C)
    set(CMAKE_C_STANDARD 17)
    set(CMAKE_C_STANDARD_REQUIRED ON)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
endif()

if(NOT TARGET rrt_common)
    add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../common" "${CMAKE_CURRENT_BINARY_DIR}/common")
endif()

add_executable(rank-reorder-toolchain-distance
    src/main.c 
    src/distance.c 
    src/hierarchical.c 

)

target_compile_options(rank-reorder-toolchain-distance PRIVATE 
    -Wall 
    -Wextra 
    -Wpedantic
)

target_link_libraries(rank-reorder-toolchain-distance PRIVATE 
    rrt::common
)
