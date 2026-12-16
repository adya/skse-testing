cmake_minimum_required(VERSION 3.20)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	project(skse_testing LANGUAGES CXX)
endif ()

add_library(testing_core STATIC src/registry.cpp src/reporters.cpp)
add_library(testing::core ALIAS testing_core)
target_include_directories(testing_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(testing_core PUBLIC cxx_std_23)

add_library(testing_main STATIC src/main.cpp)
add_library(testing::main ALIAS testing_main)
target_link_libraries(testing_main PUBLIC testing::core)

# Header-only: it compiles in the plugin, which provides CommonLibSSE and spdlog.
add_library(testing_skyrim INTERFACE)
add_library(testing::skyrim ALIAS testing_skyrim)
target_link_libraries(testing_skyrim INTERFACE testing::core)

if (MSVC)
	target_compile_options(testing_core PRIVATE /utf-8 /EHsc /permissive-)
	target_compile_options(testing_main PRIVATE /utf-8 /EHsc /permissive-)
	target_compile_options(testing_core INTERFACE /Zc:preprocessor)
endif ()

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Testing.cmake)
