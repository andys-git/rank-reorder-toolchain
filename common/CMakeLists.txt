find_package(PkgConfig REQUIRED)

pkg_check_modules(RRT_COMMON_JSON REQUIRED IMPORTED_TARGET json-c)

add_library(rrt_common STATIC src/topology_reader.c)
add_library(rrt::common ALIAS rrt_common)

target_include_directories(rrt_common PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(rrt_common PUBLIC PkgConfig::RRT_COMMON_JSON)
target_compile_features(rrt_common PUBLIC c_std_17)

set_target_properties(rrt_common PROPERTIES POSITION_INDEPENDENT_CODE ON)
