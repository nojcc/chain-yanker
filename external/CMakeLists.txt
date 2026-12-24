# Third-party libraries. The main build includes this folder. It can also be
# built and installed by itself, for a main build that sets
# CHAIN_YANKER_INSTALLED_SDL3.
cmake_minimum_required(VERSION 3.21)
project(ChainYankerExternal LANGUAGES C)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/SDL/CMakeLists.txt")
    message(FATAL_ERROR "SDL is missing. Run: git submodule update --init")
endif()

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL ${PROJECT_IS_TOP_LEVEL} CACHE BOOL "" FORCE)

# Parts of SDL that nothing here uses.
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG OFF CACHE BOOL "" FORCE)
set(SDL_TRAY OFF CACHE BOOL "" FORCE)
# The window draws its image with it.
set(SDL_RENDER ON CACHE BOOL "" FORCE)

if(PROJECT_IS_TOP_LEVEL)
    add_subdirectory(SDL)
else()
    add_subdirectory(SDL EXCLUDE_FROM_ALL)
endif()
