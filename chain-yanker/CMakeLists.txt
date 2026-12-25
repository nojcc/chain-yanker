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
    ps2/vu0.c
    ps2/include/ps2/float.h
    ps2/include/ps2/kernel.h
    ps2/include/ps2/vu0.h
    ps2/include/replacements/godhand/fpu.h
    ps2/include/replacements/godhand/vu0.h)
target_include_directories(ps2 PUBLIC ps2/include)
set_target_properties(ps2 PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)

# What translated code needs (see cmake/Translate.cmake).
add_library(translated STATIC ps2/translated.cpp ps2/include/ps2/translated.h)
target_include_directories(translated PUBLIC ps2/include)
target_link_libraries(translated PUBLIC libps2host PRIVATE SDL3::SDL3)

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
    target_compile_options(decomp PRIVATE -w -ffp-contract=off -fno-strict-aliasing -fwrapv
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

# How the copies are compiled.
function(set_decomp_options target)
    set_target_properties(${target} PROPERTIES C_STANDARD 90 C_STANDARD_REQUIRED ON C_EXTENSIONS ON)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W0 /we4013 /we4047 /we4311 /we4312
            "/FI${CMAKE_CURRENT_SOURCE_DIR}/ps2/include/ps2/decomp.h" "/FI${CMAKE_CURRENT_SOURCE_DIR}/game/decomp.h")
    else()
        # Code that puts a pointer in an int, or calls a function without declaring it,
        # doesn't build, because both lose half of a pointer.
        target_compile_options(${target} PRIVATE -ffp-contract=off -fno-strict-aliasing -fwrapv
            -Wno-everything -Werror=implicit-function-declaration -Werror=int-conversion
            -Werror=pointer-to-int-cast -Werror=int-to-pointer-cast
            "SHELL:-include \"${CMAKE_CURRENT_SOURCE_DIR}/ps2/include/ps2/decomp.h\""
            "SHELL:-include \"${CMAKE_CURRENT_SOURCE_DIR}/game/decomp.h\"")
        if(CHAIN_YANKER_SANITIZE STREQUAL "address")
            # The game's loops compare with a pointer to the end of an array, which this
            # reports although nothing reads from there.
            target_compile_options(${target} PRIVATE -fno-sanitize=array-bounds)
        endif()
    endif()
endfunction()

add_library(library-decomp OBJECT ${LIBRARY_DECOMP_SOURCES})
target_include_directories(library-decomp PRIVATE
    . bindings/include ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
target_compile_definitions(library-decomp PRIVATE GODHAND_PORT)
set_decomp_options(library-decomp)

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
    bindings/files.c
    bindings/graphics.cpp
    bindings/kernel.cpp
    bindings/memcard.cpp
    bindings/movies.cpp
    bindings/music.cpp
    bindings/packets.cpp
    bindings/pad.cpp
    bindings/sde.c
    bindings/sde_internal.h
    bindings/sif.c
    bindings/sofdec.c
    bindings/sound_driver.cpp
    bindings/sound_layer.c
    bindings/stand_in.cpp
    bindings/vu0.c
    "${FUNCTION_TABLE_DIR}/function_table.inc"
    $<TARGET_OBJECTS:decomp>
    $<TARGET_OBJECTS:library-decomp>)
target_include_directories(bindings PUBLIC bindings/include PRIVATE . "${FUNCTION_TABLE_DIR}"
    ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
target_link_libraries(bindings PUBLIC ps2 PRIVATE libps2host copy)
set_target_properties(bindings PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)

# The game's own code: functions from the decompilation, and the port's versions of
# the ones it can't take from there.
add_library(game-decomp OBJECT ${GAME_DECOMP_SOURCES})
add_library(game STATIC
    game/draw.c
    game/draw.h
    game/display.c
    game/dvd.c
    game/fade.c
    game/fade.h
    game/file_table.c
    game/files.c
    game/data.c
    game/data.h
    game/game_work.c
    game/heap.c
    game/layout.c
    game/layout.h
    game/libc.c
    game/loop.c
    game/movie.c
    game/movie.h
    game/outside.c
    game/packet.h
    game/pad.c
    game/sound.c
    game/sound.h
    game/sound_banks.c
    game/sound_effects.c
    game/tables.c
    game/text.c
    game/text.h
    game/title.c
    game/title.h
    game/title_loop.c
    $<TARGET_OBJECTS:game-decomp>)
foreach(target game-decomp game)
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
        ps2/include/replacements
        ps2/include
        "${GAME_DECOMP_DIR}/include")
    target_compile_definitions(${target} PRIVATE GODHAND_PORT)
    target_link_libraries(${target} PRIVATE bindings copy libps2host SDL3::SDL3)
endforeach()
target_include_directories(game INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
set_target_properties(game PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
set_decomp_options(game-decomp)

# The functions in here ignore their parameters.
if(NOT MSVC)
    set_source_files_properties(game/outside.c PROPERTIES COMPILE_OPTIONS -Wno-unused-parameter)
endif()

add_executable(chain-yanker src/main.cpp)
target_link_libraries(chain-yanker PRIVATE game bindings copy libps2host platform SDL3::SDL3-static)
target_compile_definitions(chain-yanker PRIVATE CHAIN_YANKER_VERSION="${PROJECT_VERSION}")
# libmpeg2 is part of the program, and its licence asks for these to go along.
add_custom_command(TARGET chain-yanker POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:chain-yanker>/licences/libmpeg2"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PROJECT_SOURCE_DIR}/external/libmpeg2/LICENSE" "${PROJECT_SOURCE_DIR}/external/libmpeg2/NOTICE"
        "$<TARGET_FILE_DIR:chain-yanker>/licences/libmpeg2"
    VERBATIM)

# Lists and extracts the files in the player's copy of the game.
add_executable(chain-yanker-files tools/files.cpp)
target_link_libraries(chain-yanker-files PRIVATE copy)

foreach(target platform copy bindings ps2 game chain-yanker chain-yanker-files)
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

    add_executable(game-files-test ../tests/game_files_test.cpp)
    target_include_directories(game-files-test PRIVATE
        ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
    target_link_libraries(game-files-test PRIVATE game bindings copy libps2host platform SDL3::SDL3-static)
    add_test(NAME game-files-test COMMAND game-files-test)
    set_tests_properties(game-files-test PROPERTIES TIMEOUT 30)

    add_executable(game-loop-test ../tests/game_loop_test.cpp)
    target_include_directories(game-loop-test PRIVATE ../libps2host/tests
        ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
    target_link_libraries(game-loop-test PRIVATE game bindings copy libps2host platform SDL3::SDL3-static)
    add_test(NAME game-loop-test COMMAND game-loop-test)
    set_tests_properties(game-loop-test PROPERTIES TIMEOUT 60)

    add_executable(game-pad-test ../tests/game_pad_test.cpp)
    target_include_directories(game-pad-test PRIVATE ../libps2host/tests
        ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
    target_link_libraries(game-pad-test PRIVATE game bindings copy libps2host platform SDL3::SDL3-static)
    add_test(NAME game-pad-test COMMAND game-pad-test)
    set_tests_properties(game-pad-test PROPERTIES TIMEOUT 30)

    add_executable(game-music-test ../tests/game_music_test.cpp)
    target_include_directories(game-music-test PRIVATE ../libps2host/src ps2/include/replacements ps2/include
        "${GAME_DECOMP_DIR}/include")
    target_link_libraries(game-music-test PRIVATE game bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME game-music-test COMMAND game-music-test)
    set_tests_properties(game-music-test PROPERTIES TIMEOUT 60)

    add_executable(game-effects-test ../tests/game_effects_test.cpp)
    target_include_directories(game-effects-test PRIVATE ../libps2host/src ps2/include/replacements ps2/include
        "${GAME_DECOMP_DIR}/include")
    target_link_libraries(game-effects-test PRIVATE game bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME game-effects-test COMMAND game-effects-test)
    set_tests_properties(game-effects-test PROPERTIES TIMEOUT 60)

    add_executable(game-movie-test ../tests/game_movie_test.cpp)
    target_include_directories(game-movie-test PRIVATE ../libps2host/src ../libps2host ../libps2host/tests
        ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
    target_link_libraries(game-movie-test PRIVATE game bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME game-movie-test COMMAND game-movie-test)
    set_tests_properties(game-movie-test PROPERTIES TIMEOUT 120)
    # Skipped without a graphics card that can do it.
    add_test(NAME game-movie-test.card COMMAND game-movie-test same)
    set_tests_properties(game-movie-test.card PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)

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

    add_executable(sound-driver-test ../tests/sound_driver_test.cpp)
    target_include_directories(sound-driver-test PRIVATE . ../libps2host/src ../libps2host/tests
        ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
    target_link_libraries(sound-driver-test PRIVATE bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME sound-driver-test COMMAND sound-driver-test)
    set_tests_properties(sound-driver-test PROPERTIES TIMEOUT 30)

    add_executable(pad-test ../tests/pad_test.cpp)
    target_include_directories(pad-test PRIVATE ../libps2host/tests)
    target_link_libraries(pad-test PRIVATE bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME pad-test COMMAND pad-test)
    set_tests_properties(pad-test PROPERTIES TIMEOUT 30)

    add_executable(game-text-test ../tests/game_text_test.cpp)
    target_include_directories(game-text-test PRIVATE ../libps2host/src
        ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
    target_link_libraries(game-text-test PRIVATE game bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME game-text-test COMMAND game-text-test)
    set_tests_properties(game-text-test PROPERTIES TIMEOUT 30)

    add_executable(game-screen-test ../tests/game_screen_test.cpp)
    target_include_directories(game-screen-test PRIVATE ../libps2host/src
        ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
    target_link_libraries(game-screen-test PRIVATE game bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME game-screen-test COMMAND game-screen-test)
    set_tests_properties(game-screen-test PROPERTIES TIMEOUT 120)

    add_executable(title-test ../tests/title_test.cpp)
    target_include_directories(title-test PRIVATE ../libps2host/src ../libps2host
        ps2/include/replacements ps2/include "${GAME_DECOMP_DIR}/include")
    target_link_libraries(title-test PRIVATE game bindings copy libps2host SDL3::SDL3-static)
    add_test(NAME title-test COMMAND title-test)
    set_tests_properties(title-test PROPERTIES TIMEOUT 120)
    # Skipped without a graphics card that can do it.
    add_test(NAME title-test.card COMMAND title-test same)
    set_tests_properties(title-test.card PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)

    add_executable(vu0-math-test ../tests/vu0_math_test.cpp)
    target_link_libraries(vu0-math-test PRIVATE bindings)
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
