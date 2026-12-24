cmake_minimum_required(VERSION 3.21)

project(ChainYanker VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/god-hand-decomp/progress/report.json")
    message(FATAL_ERROR "The decompilation is missing. Run: git submodule update --init")
endif()

find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)

include(CTest)

option(CHAIN_YANKER_INSTALLED_SDL3 "Use an SDL3 built from external/ instead of building it here" OFF)
if(CHAIN_YANKER_INSTALLED_SDL3)
    find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-static)
else()
    add_subdirectory(external)
endif()

add_subdirectory(chain-yanker)

if(BUILD_TESTING)
    add_test(NAME scripts
        COMMAND Python3::Interpreter -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}/tests" -v)
    add_test(NAME stand-ins
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/stand_ins.py")
endif()

add_custom_target(compile-report
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/compile_report.py"
    COMMENT "Measuring how much matched code compiles"
    USES_TERMINAL VERBATIM)
