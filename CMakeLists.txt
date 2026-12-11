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
    include(FetchContent)
    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.5
        GIT_SHALLOW TRUE
    )
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(raylib)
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
