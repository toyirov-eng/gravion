cmake_minimum_required(VERSION 3.20)
project(gravion VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GRAVION_HEADLESS "Build without raylib windowing (CI / headless mode)" OFF)

set(GRAVION_CORE_SOURCES
    src/lexer.cpp
    src/parser.cpp
    src/compiler.cpp
    src/physics.cpp
    src/vm.cpp
    src/renderer.cpp
)

add_library(gravion_core STATIC ${GRAVION_CORE_SOURCES})
target_include_directories(gravion_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(gravion_core PRIVATE -Wall -Wextra -Wpedantic)

if(NOT GRAVION_HEADLESS)
    find_package(raylib 5.0 QUIET)
    if(NOT raylib_FOUND)
        include(FetchContent)
        set(FETCHCONTENT_QUIET OFF)
        message(STATUS "raylib 5.0+ not found locally — downloading raylib 5.5 archive (first build only)...")
        FetchContent_Declare(
            raylib
            URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(raylib)
    endif()
    target_link_libraries(gravion_core PUBLIC raylib)
else()
    target_compile_definitions(gravion_core PUBLIC GRAVION_HEADLESS)
endif()

add_executable(gravion src/main.cpp)
target_link_libraries(gravion PRIVATE gravion_core)

enable_testing()
add_executable(gravion_tests tests/test_gravion.cpp)
target_link_libraries(gravion_tests PRIVATE gravion_core)
target_compile_definitions(gravion_tests PRIVATE GRAVION_HEADLESS)
add_test(NAME gravion_unit_tests COMMAND gravion_tests)
