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

add_executable(chain-yanker src/main.cpp)
target_link_libraries(chain-yanker PRIVATE platform)
target_compile_definitions(chain-yanker PRIVATE CHAIN_YANKER_VERSION="${PROJECT_VERSION}")

foreach(target platform chain-yanker)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endforeach()

if(BUILD_TESTING)
    add_test(NAME runs COMMAND chain-yanker)
endif()
