cmake_minimum_required(VERSION 3.18)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(rrt_mpi_binding_verifier LANGUAGES C)
    set(CMAKE_C_STANDARD 17)
    set(CMAKE_C_STANDARD_REQUIRED ON)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
endif()

if(NOT TARGET rrt_common)
    add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../../common" "${CMAKE_CURRENT_BINARY_DIR}/common")
endif()


find_package(MPI REQUIRED COMPONENTS C)

add_executable(rank-reorder-toolchain-binding 
    binding.c 
)


target_compile_options(rank-reorder-toolchain-binding PRIVATE 
    -Wall 
    -Wextra 
    -Wpedantic
)

target_link_libraries(rank-reorder-toolchain-binding PRIVATE 
    MPI::MPI_C 
    rrt::common
)
