add_subdirectory(platform)

# Portable versions of PS2 hardware that game code uses directly. Game code needs
# ps2/include/replacements ahead of the decompilation's include folder, so that
# the headers there replace the decompilation's.
add_library(ps2 STATIC
    ps2/float.c
    ps2/vu0.c
    ps2/include/ps2/float.h
    ps2/include/ps2/vu0.h
    ps2/include/replacements/godhand/fpu.h
    ps2/include/replacements/godhand/vu0.h)
target_include_directories(ps2 PUBLIC ps2/include)
set_target_properties(ps2 PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)

# Files from the decompilation that the port builds as they are. For now, these
# are functions of the VU0 math library, and libps2 has the rest of that library.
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

add_executable(chain-yanker src/main.cpp)
target_link_libraries(chain-yanker PRIVATE platform)
target_compile_definitions(chain-yanker PRIVATE CHAIN_YANKER_VERSION="${PROJECT_VERSION}")

# Lists and extracts the files in the player's copy of the game.
add_executable(chain-yanker-files tools/files.cpp)
target_include_directories(chain-yanker-files PRIVATE platform)
target_link_libraries(chain-yanker-files PRIVATE platform)

foreach(target platform libps2 ps2 chain-yanker chain-yanker-files)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endforeach()

# Stand-ins ignore most of their parameters.
if(MSVC)
    target_compile_options(libps2 PRIVATE /wd4100)
else()
    target_compile_options(libps2 PRIVATE -Wno-unused-parameter)
endif()

if(BUILD_TESTING)
    # Runs both programs on a made-up game.
    add_test(NAME programs-test COMMAND Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/programs_test.py"
        "$<TARGET_FILE:chain-yanker>" "$<TARGET_FILE:chain-yanker-files>")
    set_tests_properties(programs-test PROPERTIES TIMEOUT 60)

    add_executable(files-test ../tests/files_test.cpp)
    target_include_directories(files-test PRIVATE platform)
    target_link_libraries(files-test PRIVATE libps2 platform)
    add_test(NAME files-test COMMAND files-test)
    set_tests_properties(files-test PROPERTIES TIMEOUT 30)

    add_executable(pad-test ../tests/pad_test.cpp)
    target_include_directories(pad-test PRIVATE platform)
    target_link_libraries(pad-test PRIVATE libps2 platform)
    add_test(NAME pad-test COMMAND pad-test)
    set_tests_properties(pad-test PROPERTIES TIMEOUT 30)

    add_executable(vu0-math-test ../tests/vu0_math_test.cpp)
    target_link_libraries(vu0-math-test PRIVATE libps2)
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
