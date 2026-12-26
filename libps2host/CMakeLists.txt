cmake_minimum_required(VERSION 3.21)

project(libps2host VERSION 0.1.0 LANGUAGES C CXX)

option(LIBPS2HOST_TESTS "Build libps2host's tests" ${PROJECT_IS_TOP_LEVEL})
option(LIBPS2HOST_SAMPLE "Build libps2host's sample program" ${PROJECT_IS_TOP_LEVEL})

# A program that includes this folder adds SDL3 and the video decoder, mpeg2, first. By
# itself, the library uses an installed SDL3, which SDL3_ROOT can point to, and builds the
# decoder from the folder next to it.
if(NOT TARGET SDL3::SDL3)
    find_package(SDL3 REQUIRED CONFIG)
endif()
if(NOT TARGET mpeg2)
    add_subdirectory(../external/mpeg2 mpeg2)
endif()

# The shaders are part of the library as text. Whoever runs them compiles them.
set(SHADERS "${CMAKE_CURRENT_BINARY_DIR}/shaders.cpp")
add_custom_command(OUTPUT "${SHADERS}"
    COMMAND "${CMAKE_COMMAND}" "-DOUTPUT=${SHADERS}" -DNAME=ps2HostShaders "-DSOURCES=src/graphics/pixel.h,src/graphics/shaders.metal"
        -P cmake/embed_text.cmake
    DEPENDS cmake/embed_text.cmake src/graphics/pixel.h src/graphics/shaders.metal
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    VERBATIM)
set(DRAWING_SHADERS "${CMAKE_CURRENT_BINARY_DIR}/drawing_shaders.cpp")
add_custom_command(OUTPUT "${DRAWING_SHADERS}"
    COMMAND "${CMAKE_COMMAND}" "-DOUTPUT=${DRAWING_SHADERS}" -DNAME=ps2HostDrawingShaders
        "-DSOURCES=src/drawing/pixel.h,src/drawing/shaders.metal" -P cmake/embed_text.cmake
    DEPENDS cmake/embed_text.cmake src/drawing/pixel.h src/drawing/shaders.metal
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    VERBATIM)
set_source_files_properties(src/graphics/shaders.metal src/drawing/shaders.metal PROPERTIES HEADER_FILE_ONLY ON)

add_library(libps2host STATIC
    include/ps2host/audio.h
    include/ps2host/drawing.h
    include/ps2host/graphics.h
    include/ps2host/input.h
    include/ps2host/memory.h
    include/ps2host/memory_card.h
    include/ps2host/mpeg.h
    include/ps2host/os.h
    include/ps2host/record.h
    include/ps2host/time.h
    include/ps2host/video.h
    src/audio/audio.cpp
    src/audio/mixer.cpp
    src/audio/mixer.h
    src/audio/streams.cpp
    src/audio/streams.h
    src/audio/voices.cpp
    src/audio/voices.h
    src/drawing/drawing.cpp
    src/drawing/graphics_card.cpp
    src/drawing/graphics_card.h
    src/drawing/pixel.h
    src/drawing/processor.cpp
    src/drawing/renderer.h
    src/drawing/shaders.metal
    "${DRAWING_SHADERS}"
    src/graphics/chip.cpp
    src/graphics/chip.h
    src/graphics/display.cpp
    src/graphics/graphics_card.cpp
    src/graphics/graphics_card.h
    src/graphics/memory.cpp
    src/graphics/memory.h
    src/graphics/packets.cpp
    src/graphics/pixel.h
    src/graphics/processor.cpp
    src/graphics/renderer.h
    src/graphics/shaders.metal
    "${SHADERS}"
    src/input/input.cpp
    src/input/input.h
    src/input/mapping.cpp
    src/input/mapping.h
    src/memory/memory.cpp
    src/memory/pages.h
    src/memory/pages_posix.cpp
    src/memory_card/memory_card.cpp
    src/os/scheduler.cpp
    src/record/record.cpp
    src/time/time.cpp
    src/video/mpeg.cpp
    src/video/window.cpp
    src/video/window.h)
set_target_properties(libps2host PROPERTIES
    OUTPUT_NAME ps2host CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(libps2host PUBLIC include PRIVATE src)
target_link_libraries(libps2host PRIVATE SDL3::SDL3 mpeg2)
if(MSVC)
    target_compile_options(libps2host PRIVATE /W4)
else()
    # Without the last one, the processor would round differently from a graphics card.
    target_compile_options(libps2host PRIVATE -Wall -Wextra -ffp-contract=off)
endif()

if(LIBPS2HOST_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
if(LIBPS2HOST_SAMPLE)
    add_subdirectory(sample)
endif()
