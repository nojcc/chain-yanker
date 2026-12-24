# Each supported system has a folder in os/. Nothing outside os/ may depend on the
# system it's built for.
set(PLATFORM_DIR_Darwin macos)

if(NOT DEFINED PLATFORM_DIR_${CMAKE_SYSTEM_NAME})
    message(FATAL_ERROR "There is no platform folder for ${CMAKE_SYSTEM_NAME}.")
endif()

add_library(platform STATIC
    audio/audio.cpp
    audio/audio.h
    clock.cpp
    files/afs.cpp
    files/afs.h
    files/config.cpp
    files/file.cpp
    files/file.h
    files/file_list.cpp
    files/file_list.h
    files/game.cpp
    files/game.h
    input/input.cpp
    input/input.h
    input/mapping.cpp
    input/mapping.h
    os/${PLATFORM_DIR_${CMAKE_SYSTEM_NAME}}/platform.cpp
    platform.cpp
    window/window.cpp
    window/window.h
    include/platform/clock.h
    include/platform/files.h
    include/platform/game.h
    include/platform/pad.h
    include/platform/platform.h)
target_include_directories(platform PUBLIC include PRIVATE .)
target_link_libraries(platform PUBLIC SDL3::SDL3-static)

# Stand-ins for the PS2 library functions the game calls. scripts/stand_ins.py
# checks them against docs/platform-calls.csv and the decompilation.
set(LIBPS2_GROUPS cri files graphics kernel memcard pad sde sif sound_layer vu0)
add_library(libps2 STATIC libps2/stand_in.c libps2/include/libps2/stand_in.h
    libps2/include/libps2/system.h)
foreach(group ${LIBPS2_GROUPS})
    target_sources(libps2 PRIVATE libps2/${group}.c libps2/include/libps2/${group}.h)
endforeach()
target_include_directories(libps2 PUBLIC libps2/include)
target_sources(libps2 PRIVATE $<TARGET_OBJECTS:decomp>)
target_link_libraries(libps2 PUBLIC ps2 PRIVATE platform)
set_target_properties(libps2 PROPERTIES OUTPUT_NAME ps2-stand-ins C_STANDARD 11 C_STANDARD_REQUIRED ON)
