cmake_minimum_required(VERSION 3.21)

project(libchainyanker VERSION 0.1.0 LANGUAGES C CXX)

option(LIBCHAINYANKER_TESTS "Build libchainyanker's tests" ${PROJECT_IS_TOP_LEVEL})
option(LIBCHAINYANKER_SAMPLE "Build libchainyanker's sample program" ${PROJECT_IS_TOP_LEVEL})

if(NOT TARGET SDL3::SDL3-static)
    add_subdirectory(../external external)
endif()

add_library(libchainyanker STATIC
    include/chainyanker/audio.h
    include/chainyanker/input.h
    include/chainyanker/os.h
    include/chainyanker/record.h
    include/chainyanker/time.h
    include/chainyanker/video.h
    src/audio/audio.cpp
    src/input/input.cpp
    src/input/input.h
    src/input/mapping.cpp
    src/input/mapping.h
    src/os/scheduler.cpp
    src/record/record.cpp
    src/time/time.cpp
    src/video/window.cpp)
set_target_properties(libchainyanker PROPERTIES
    OUTPUT_NAME chainyanker CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(libchainyanker PUBLIC include PRIVATE src)
target_link_libraries(libchainyanker PRIVATE SDL3::SDL3-static)
if(MSVC)
    target_compile_options(libchainyanker PRIVATE /W4)
else()
    target_compile_options(libchainyanker PRIVATE -Wall -Wextra)
endif()

if(LIBCHAINYANKER_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
if(LIBCHAINYANKER_SAMPLE)
    add_subdirectory(sample)
endif()
