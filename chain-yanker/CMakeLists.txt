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

add_executable(chain-yanker src/main.cpp)
target_link_libraries(chain-yanker PRIVATE platform)
target_compile_definitions(chain-yanker PRIVATE CHAIN_YANKER_VERSION="${PROJECT_VERSION}")

foreach(target platform libps2 ps2 chain-yanker)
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
    add_test(NAME starts-and-quits COMMAND chain-yanker --headless --frames 10)
    set_tests_properties(starts-and-quits PROPERTIES TIMEOUT 30)

    add_executable(pad-test ../tests/pad_test.cpp)
    target_include_directories(pad-test PRIVATE platform)
    target_link_libraries(pad-test PRIVATE libps2 platform)
    add_test(NAME pad-test COMMAND pad-test)
    set_tests_properties(pad-test PROPERTIES TIMEOUT 30)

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
