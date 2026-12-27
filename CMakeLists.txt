cmake_minimum_required(VERSION 3.21)
# Names a library only once for a linker that doesn't need it twice. Apple's warns about that.
if(POLICY CMP0156)
    cmake_policy(SET CMP0156 NEW)
endif()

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

# scripts/sanitize.py sets this. SDL3 is left out, because it's added above.
set(CHAIN_YANKER_SANITIZE "" CACHE STRING "Run-time checks to build in: address, thread or nothing")
if(CHAIN_YANKER_SANITIZE STREQUAL "address" AND MSVC)
    add_compile_options(/fsanitize=address)
elseif(CHAIN_YANKER_SANITIZE STREQUAL "address")
    # Without -fno-common, C's global variables that start as 0 aren't checked.
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-common)
    add_link_options(-fsanitize=address,undefined)
elseif(CHAIN_YANKER_SANITIZE STREQUAL "thread" AND NOT MSVC)
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
    add_link_options(-fsanitize=thread)
    # The check keeps its own data where the console's memory usually goes.
    add_compile_definitions(PS2HOST_MEMORY=0xA00000000ull)
elseif(CHAIN_YANKER_SANITIZE)
    message(FATAL_ERROR "CHAIN_YANKER_SANITIZE can't be ${CHAIN_YANKER_SANITIZE} with this compiler")
endif()

add_subdirectory(external/mpeg2)

include(cmake/Translate.cmake)

set(LIBPS2HOST_TESTS ${BUILD_TESTING} CACHE BOOL "Build libps2host's tests")
set(LIBPS2HOST_SAMPLE ${BUILD_TESTING} CACHE BOOL "Build libps2host's sample program")
add_subdirectory(libps2host)
add_subdirectory(chain-yanker)
if(BUILD_TESTING)
    add_subdirectory(tests/translate)
endif()

if(BUILD_TESTING AND NOT CHAIN_YANKER_SANITIZE)
    add_test(NAME scripts
        COMMAND Python3::Interpreter -m unittest discover -s "${CMAKE_CURRENT_SOURCE_DIR}/tests" -v)
    add_test(NAME stand-ins
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/stand_ins.py")
    add_test(NAME library-is-generic
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_library.py")
    add_test(NAME left-out
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/left_out.py")
    add_test(NAME waiting
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/waiting.py")
endif()

add_custom_target(compile-report
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/compile_report.py"
    COMMENT "Measuring how much matched code compiles"
    USES_TERMINAL VERBATIM)
