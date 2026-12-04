cmake_minimum_required(VERSION 3.20)

project(ContactGloveMotionBuilderV2 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8)
endif()

if(WIN32)
    set(_cgmb_plugin_default ON)
else()
    set(_cgmb_plugin_default OFF)
endif()

option(CGMB_BUILD_PLUGIN
    "Build the MotionBuilder plugin (Windows only, requires OpenRealitySDK)"
    ${_cgmb_plugin_default})
option(CGMB_BUILD_TESTS "Build the MotionBuilder-independent tests" ON)

include(cmake/ContactGloveSDK.cmake)

add_subdirectory(core)

add_executable(cgmb_probe tools/cgmb_probe.cpp)
target_link_libraries(cgmb_probe PRIVATE cgmb_core)

if(CGMB_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(CGMB_BUILD_PLUGIN)
    add_subdirectory(plugin)
endif()
