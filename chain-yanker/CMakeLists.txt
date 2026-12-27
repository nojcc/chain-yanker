# Each supported system has a folder in platform/. Nothing outside those may depend
# on the system it's built for.
set(PLATFORM_DIR_Darwin macos)
if(NOT DEFINED PLATFORM_DIR_${CMAKE_SYSTEM_NAME})
    message(FATAL_ERROR "There is no platform folder for ${CMAKE_SYSTEM_NAME}.")
endif()
add_library(platform STATIC platform/${PLATFORM_DIR_${CMAKE_SYSTEM_NAME}}/platform.cpp platform/platform.h)
target_include_directories(platform PUBLIC .)

# Reads the player's copy of the game.
add_library(copy STATIC
    copy/afs.cpp
    copy/afs.h
    copy/config.cpp
    copy/contents.cpp
    copy/contents.h
    copy/copy.cpp
    copy/copy.h
    copy/disc.cpp
    copy/disc.h
    copy/file.cpp
    copy/file.h
    copy/file_list.cpp
    copy/file_list.h
    copy/files.h
    copy/folder.h
    copy/program.cpp
    copy/program.h)
target_include_directories(copy PUBLIC .)
target_link_libraries(copy PUBLIC SDL3::SDL3-static)

# Portable versions of PS2 hardware that game code uses directly. Game code needs
# ps2/include/replacements ahead of the decompilation's include folder, so that
# the headers there replace the decompilation's.
add_library(ps2 STATIC
    ps2/float.c
    ps2/libc.cpp
    ps2/vu0.c
    ps2/include/ps2/float.h
    ps2/include/ps2/kernel.h
    ps2/include/ps2/libc.h
    ps2/include/ps2/vu0.h
    ps2/include/replacements/godhand/fpu.h
    ps2/include/replacements/godhand/sync.h
    ps2/include/replacements/godhand/vu0.h)
target_include_directories(ps2 PUBLIC ps2/include)
target_link_libraries(ps2 PRIVATE libps2host)
set_target_properties(ps2 PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)

# What translated code needs (see cmake/Translate.cmake).
add_library(translated STATIC ps2/translated.cpp ps2/include/ps2/translated.h)
target_include_directories(translated PUBLIC ps2/include)
target_link_libraries(translated PUBLIC libps2host PRIVATE SDL3::SDL3)
target_compile_options(translated PRIVATE ${CHANGES_ROUNDING})

# Files from the decompilation that the port builds as they are. For now, these
# are functions of the VU0 math library, and bindings/ has the rest of that library.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS decomp-sources.txt)
file(STRINGS decomp-sources.txt DECOMP_SOURCES REGEX "^[^#]")
list(TRANSFORM DECOMP_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/god-hand-decomp/src/")
add_library(decomp OBJECT ${DECOMP_SOURCES})
target_include_directories(decomp PRIVATE
    ps2/include/vu0-math
    ps2/include/replacements
    ps2/include
    "${PROJECT_SOURCE_DIR}/god-hand-decomp/include")
target_compile_definitions(decomp PRIVATE GODHAND_PORT)
set_target_properties(decomp PROPERTIES C_STANDARD 90 C_STANDARD_REQUIRED ON C_EXTENSIONS ON)
if(MSVC)
    target_compile_options(decomp PRIVATE /w "/FI${CMAKE_CURRENT_SOURCE_DIR}/ps2/include/ps2/decomp.h")
else()
    # The game was built by a compiler that didn't merge a multiplication and an
    # addition into one operation, or assume that types never alias.
    target_compile_options(decomp PRIVATE -w ${CHANGES_ROUNDING} -ffp-contract=off -fno-strict-aliasing -fwrapv
        -include "${CMAKE_CURRENT_SOURCE_DIR}/ps2/include/ps2/decomp.h")
endif()

# The script writes copies of the decompilation's files that hold only the functions
# in decomp-functions.txt, for the game, and decomp-library-functions.txt, for the
# PS2's libraries.
set(GAME_DECOMP_DIR "${CMAKE_CURRENT_BINARY_DIR}/game-decomp")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/scripts/decomp_functions.py" "${GAME_DECOMP_DIR}"
    OUTPUT_VARIABLE GAME_DECOMP_SOURCES OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY)
string(REPLACE "\n" ";" GAME_DECOMP_SOURCES "${GAME_DECOMP_SOURCES}")
file(STRINGS decomp-functions.txt GAME_DECOMP_ORIGINALS REGEX "^[^#]")
file(STRINGS decomp-library-functions.txt LIBRARY_DECOMP_SOURCES REGEX "^[^#]")
list(APPEND GAME_DECOMP_ORIGINALS ${LIBRARY_DECOMP_SOURCES})
list(TRANSFORM GAME_DECOMP_ORIGINALS REPLACE " .*" "")
list(TRANSFORM LIBRARY_DECOMP_SOURCES REPLACE " .*" "")
list(TRANSFORM LIBRARY_DECOMP_SOURCES PREPEND "${GAME_DECOMP_DIR}/library/")
list(REMOVE_ITEM GAME_DECOMP_SOURCES ${LIBRARY_DECOMP_SOURCES})
list(TRANSFORM GAME_DECOMP_ORIGINALS PREPEND "${PROJECT_SOURCE_DIR}/god-hand-decomp/src/")
file(GLOB_RECURSE GAME_DECOMP_HEADERS CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/god-hand-decomp/include/*")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    decomp-functions.txt decomp-library-functions.txt decomp-fixes.json
    "${PROJECT_SOURCE_DIR}/scripts/decomp_functions.py" "${PROJECT_SOURCE_DIR}/scripts/compile_report.py"
    ${GAME_DECOMP_ORIGINALS} ${GAME_DECOMP_HEADERS})

# The PS2 library functions that the game calls, under the names it calls them by.
# libps2host does the work of the ones that do any, and records the calls to the
# others. scripts/stand_ins.py checks them against docs/platform-calls.csv and the
# decompilation.
set(FUNCTION_TABLE_DIR "${CMAKE_CURRENT_BINARY_DIR}/bindings")
file(MAKE_DIRECTORY "${FUNCTION_TABLE_DIR}")
add_custom_command(OUTPUT "${FUNCTION_TABLE_DIR}/function_table.inc"
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/scripts/stand_ins.py"
        --table "${FUNCTION_TABLE_DIR}/function_table.inc"
    DEPENDS "${PROJECT_SOURCE_DIR}/docs/stand-ins.csv" "${PROJECT_SOURCE_DIR}/scripts/stand_ins.py"
    VERBATIM)
add_library(bindings STATIC
    bindings/adx.c
    bindings/cri.c
    bindings/cri_internal.h
    bindings/drawing.cpp
    bindings/files.c
    bindings/graphics.cpp
    bindings/kernel.cpp
    bindings/memcard.cpp
    bindings/movies.cpp
    bindings/music.cpp
    bindings/pad.cpp
    bindings/sif.c
    bindings/sofdec.c
    bindings/sound_driver.cpp
    bindings/stand_in.cpp
    bindings/system.cpp
    bindings/vu0.c
    "${FUNCTION_TABLE_DIR}/function_table.inc"
    $<TARGET_OBJECTS:decomp>)
target_include_directories(bindings PUBLIC bindings/include PRIVATE . "${FUNCTION_TABLE_DIR}"
    ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
target_link_libraries(bindings PUBLIC ps2 PRIVATE libps2host copy)
set_target_properties(bindings PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)

# The game's own code, and the parts of the PS2's libraries that work on the game's data:
# functions from the decompilation, and the port's versions of the ones it can't take from
# there. Their pointers have 4 bytes, as on the PS2 (see cmake/Translate.cmake).
set(SYMBOLS "${PROJECT_SOURCE_DIR}/god-hand-decomp/config/symbol_addrs.txt")
set(GAME_INCLUDES . bindings/include ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
list(TRANSFORM GAME_INCLUDES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/" REGEX "^[^/]")
set(GAME_OPTIONS SYMBOLS "${SYMBOLS}" INCLUDES ${GAME_INCLUDES} FLAGS -DGODHAND_PORT)
add_translated_bridge(game-bridge HEADER game/functions.h LIKE_PS2 bindings/vu0.h ps2/float.h ps2/vu0.h
    LINK bindings copy ${GAME_OPTIONS})
# The game was written for a compiler that let a number be a pointer.
set(DECOMP_FLAGS -w -Wno-error=implicit-function-declaration -Wno-int-conversion -Wno-return-mismatch
    -Wno-incompatible-function-pointer-types -include ps2/decomp.h -include game/decomp.h)
add_translated_library(library-decomp SOURCES ${LIBRARY_DECOMP_SOURCES} STANDARD gnu89 BRIDGE game-bridge
    ${GAME_OPTIONS} ${DECOMP_FLAGS})
add_translated_library(game-decomp SOURCES ${GAME_DECOMP_SOURCES} STANDARD gnu89 BRIDGE game-bridge
    ${GAME_OPTIONS} ${DECOMP_FLAGS})
add_translated_library(game-port
    SOURCES
        bindings/sde.c
        bindings/sound_layer.c
        game/data.c
        game/display.c
        game/draw.c
        game/dvd.c
        game/fade.c
        game/file_table.c
        game/files.c
        game/floor.c
        game/model.c
        game/motion.c
        game/player.c
        game/heap.c
        game/layout.c
        game/lights.c
        game/libc.c
        game/loop.c
        game/movie.c
        game/outside.c
        game/pad.c
        game/room.c
        game/scenery.c
        game/camera.c
        game/room_change.c
        game/sound.c
        game/sound_banks.c
        game/sound_effects.c
        game/text.c
        game/title.c
        tools/room_tools.c
    BRIDGE game-bridge
    # Most files need only some of the functions that a header defines.
    ${GAME_OPTIONS} -Wall -Wextra -Wno-unused-function -Wno-unused-parameter)
add_translated_headers(game-headers HEADER game/shared.h
    ROOTS bindings/include ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include" .
    BRIDGE game-bridge ${GAME_OPTIONS})
add_library(game STATIC)
add_translated_code(game FROM game-bridge library-decomp game-decomp game-port)
target_include_directories(game INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(chain-yanker src/main.cpp)
target_link_libraries(chain-yanker PRIVATE game bindings copy libps2host platform SDL3::SDL3-static)
target_compile_definitions(chain-yanker PRIVATE CHAIN_YANKER_VERSION="${PROJECT_VERSION}")
# libmpeg2 is part of the program, and its license asks for these to go along.
add_custom_command(TARGET chain-yanker POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:chain-yanker>/licenses/libmpeg2"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PROJECT_SOURCE_DIR}/external/libmpeg2/LICENSE" "${PROJECT_SOURCE_DIR}/external/libmpeg2/NOTICE"
        "$<TARGET_FILE_DIR:chain-yanker>/licenses/libmpeg2"
    VERBATIM)

# Lists and extracts the files in the player's copy of the game.
add_executable(chain-yanker-files tools/files.cpp)
target_link_libraries(chain-yanker-files PRIVATE copy)

foreach(target platform copy bindings ps2 chain-yanker chain-yanker-files)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endforeach()

# Stand-ins ignore most of their parameters.
if(MSVC)
    target_compile_options(bindings PRIVATE /wd4100)
else()
    target_compile_options(bindings PRIVATE -Wno-unused-parameter)
endif()

if(BUILD_TESTING)
    # Runs both programs on a made-up game.
    add_test(NAME programs-test COMMAND Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/programs_test.py"
        "$<TARGET_FILE:chain-yanker>" "$<TARGET_FILE:chain-yanker-files>")
    set_tests_properties(programs-test PROPERTIES TIMEOUT 60)

    add_executable(adx-test ../tests/adx_test.cpp)
    target_link_libraries(adx-test PRIVATE bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME adx-test COMMAND adx-test)
    set_tests_properties(adx-test PROPERTIES TIMEOUT 30)

    add_executable(contents-test ../tests/contents_test.cpp)
    target_link_libraries(contents-test PRIVATE copy SDL3::SDL3-static)
    add_test(NAME contents-test COMMAND contents-test)
    set_tests_properties(contents-test PROPERTIES TIMEOUT 30)

    add_executable(files-test ../tests/files_test.cpp)
    target_link_libraries(files-test PRIVATE bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME files-test COMMAND files-test)
    add_test(NAME files-test.image COMMAND files-test image)
    set_tests_properties(files-test files-test.image PROPERTIES TIMEOUT 30)

    add_executable(memcard-test ../tests/memcard_test.cpp)
    target_link_libraries(memcard-test PRIVATE bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME memcard-test COMMAND memcard-test)
    set_tests_properties(memcard-test PROPERTIES TIMEOUT 30)

    add_executable(movies-test ../tests/movies_test.cpp)
    target_include_directories(movies-test PRIVATE ../libps2host/src ../libps2host/tests)
    target_link_libraries(movies-test PRIVATE bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME movies-test COMMAND movies-test)
    set_tests_properties(movies-test PROPERTIES TIMEOUT 60)

    add_executable(music-test ../tests/music_test.cpp)
    target_include_directories(music-test PRIVATE ../libps2host/src)
    target_link_libraries(music-test PRIVATE bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME music-test COMMAND music-test)
    set_tests_properties(music-test PROPERTIES TIMEOUT 30)

    add_executable(pad-test ../tests/pad_test.cpp)
    target_include_directories(pad-test PRIVATE ../libps2host/tests)
    target_link_libraries(pad-test PRIVATE bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME pad-test COMMAND pad-test)
    set_tests_properties(pad-test PROPERTIES TIMEOUT 30)

    # These run the game's code.
    function(add_game_test name seconds)
        string(REPLACE "-" "_" file "${name}")
        add_executable(${name} "../tests/${file}.cpp")
        target_include_directories(${name} PRIVATE ../libps2host ../libps2host/src ../libps2host/tests)
        # The headers for C++ have to be found first.
        target_link_libraries(${name} PRIVATE game-headers game bindings copy libps2host platform SDL3::SDL3-static)
        add_test(NAME ${name} COMMAND ${name})
        set_tests_properties(${name} PROPERTIES TIMEOUT ${seconds})
    endfunction()
    add_game_test(game-files-test 30)
    add_game_test(game-loop-test 60)
    add_game_test(game-pad-test 30)
    add_game_test(game-music-test 60)
    add_game_test(game-effects-test 60)
    add_game_test(game-movie-test 120)
    add_game_test(game-room-test 30)
    add_game_test(game-text-test 30)
    add_game_test(game-scenery-test 60)
    add_game_test(game-floor-test 60)
    add_game_test(game-player-test 60)
    add_game_test(game-screen-test 120)
    add_game_test(room-tools-test 60)
    add_game_test(sound-driver-test 30)
    add_game_test(title-test 120)
    # Skipped without a graphics card that can do it.
    foreach(name game-movie-test title-test)
        add_test(NAME ${name}.card COMMAND ${name} same)
        set_tests_properties(${name}.card PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
    endforeach()

    add_executable(vu0-math-test ../tests/vu0_math_test.cpp)
    target_link_libraries(vu0-math-test PRIVATE bindings libps2host)
    add_test(NAME vu0-math-test COMMAND vu0-math-test)

    add_executable(vu0-test-c89 ../tests/vu0_test.c)
    set_target_properties(vu0-test-c89 PROPERTIES C_STANDARD 90 C_STANDARD_REQUIRED ON)
    add_executable(vu0-test-cxx98 ../tests/vu0_test_cxx98.cpp)
    set_target_properties(vu0-test-cxx98 PROPERTIES CXX_STANDARD 98 CXX_STANDARD_REQUIRED ON)
    foreach(test vu0-test-c89 vu0-test-cxx98)
        target_include_directories(${test} PRIVATE ps2/include/replacements)
        target_link_libraries(${test} PRIVATE ps2)
        add_test(NAME ${test} COMMAND ${test})
    endforeach()
endif()
