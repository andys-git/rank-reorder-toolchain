cmake_minimum_required(VERSION 3.18)

project(rank_reorder_toolchain LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(RRT_BUILD_HARDWARE_TOPOLOGY "Build modules/hardware-topology" ON)
if(RRT_BUILD_HARDWARE_TOPOLOGY)
    add_subdirectory(modules/hardware-topology)
endif()

option(RRT_BUILD_HARDWARE_BENCHMARK "Build modules/hardware-benchmark" ON)
if(RRT_BUILD_HARDWARE_BENCHMARK)
    add_subdirectory(modules/hardware-benchmark)
endif()

option(RRT_BUILD_HARDWARE_COST_MODEL "Build modules/hardware-cost-model" ON)
if(RRT_BUILD_HARDWARE_COST_MODEL)
    add_subdirectory(modules/hardware-cost-model)
endif()

option(RRT_BUILD_MAPPER "Build modules/mapper" ON)
if(RRT_BUILD_MAPPER)
    add_subdirectory(modules/mapper)
endif()

option(RRT_BUILD_APPLICATION_PROFILER "Build modules/application-profiler" ON)
if(RRT_BUILD_APPLICATION_PROFILER)
    add_subdirectory(modules/application-profiler)
endif()

option(RRT_BUILD_MPI_BINDING_VERIFIER "Build tools/mpi-binding-verifier" ON)
if(RRT_BUILD_MPI_BINDING_VERIFIER)
    add_subdirectory(tools/mpi-binding-verifier)
endif()

option(RRT_BUILD_RANKFILE_EDITOR "Build tools/rankfile-editor" ON)
if(RRT_BUILD_RANKFILE_EDITOR)
    add_subdirectory(tools/rankfile-editor)
endif()

option(RRT_BUILD_JULIA "Build benchmarks/julia" ON)
if(RRT_BUILD_JULIA)
    add_subdirectory(benchmarks/julia)
endif()

