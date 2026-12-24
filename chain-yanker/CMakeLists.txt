# Each supported system has a folder in platform/. Nothing outside platform/ may
# depend on the system it's built for.
set(PLATFORM_DIR_Darwin macos)

if(NOT DEFINED PLATFORM_DIR_${CMAKE_SYSTEM_NAME})
    message(FATAL_ERROR "There is no platform folder for ${CMAKE_SYSTEM_NAME}.")
endif()

add_library(platform STATIC
    platform/platform.h
    platform/${PLATFORM_DIR_${CMAKE_SYSTEM_NAME}}/platform.cpp)
target_include_directories(platform PUBLIC platform)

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

foreach(target platform ps2 chain-yanker)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endforeach()

if(BUILD_TESTING)
    add_test(NAME runs COMMAND chain-yanker)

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
