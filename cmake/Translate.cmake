# Builds C code whose pointers take 4 bytes, like the PS2's. scripts/translate.py rewrites it first, and explains how.
#
#   add_translated_bridge(game-bridge HEADER functions.h LINK bindings)
#   add_translated_library(game-code SOURCES a.c b.c BRIDGE game-bridge)
#   add_translated_headers(game-headers HEADER headers.h ROOTS game BRIDGE game-bridge)
#   add_translated_code(game FROM game-bridge game-code)
#   target_link_libraries(test PRIVATE game game-headers)
#
# Each function also takes INCLUDES, the folders to look for headers in, FLAGS for the compiler, and SYMBOLS, a file with
# the PS2's addresses.

# The code changes how the processor rounds, which a compiler only expects with this.
set(CHANGES_ROUNDING -frounding-math)

# The syntax tree comes from clang, even if another compiler builds the program.
if(CMAKE_C_COMPILER_ID MATCHES "Clang" AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(TRANSLATE_CLANG "${CMAKE_C_COMPILER}")
else()
    find_program(TRANSLATE_CLANG clang REQUIRED)
endif()
set(TRANSLATE_SCRIPT "${PROJECT_SOURCE_DIR}/scripts/translate.py")

# Each file has a number, which says where in memory its own variables are.
set_property(GLOBAL PROPERTY TRANSLATED_FILE_COUNT 0)
function(take_translated_number target variable)
    get_property(number GLOBAL PROPERTY TRANSLATED_FILE_COUNT)
    math(EXPR next "${number} + 1")
    set_property(GLOBAL PROPERTY TRANSLATED_FILE_COUNT ${next})
    set_property(TARGET ${target} APPEND PROPERTY TRANSLATED_FILES ${number})
    set(${variable} ${number} PARENT_SCOPE)
endfunction()

# Runs the script. The options are those of the function that calls this, which has read them.
function(run_translation mode input output)
    cmake_parse_arguments(PARSE_ARGV 3 run "" "" "ALSO;WITH")
    get_filename_component(input "${input}" ABSOLUTE)
    list(TRANSFORM arg_INCLUDES PREPEND "-I")
    if(arg_SYMBOLS)
        get_filename_component(symbols "${arg_SYMBOLS}" ABSOLUTE)
        list(APPEND run_WITH --symbols "${symbols}")
    endif()
    if(arg_BRIDGE)
        get_target_property(renames ${arg_BRIDGE} TRANSLATED_RENAMES)
    endif()
    add_custom_command(OUTPUT "${output}" ${run_ALSO}
        COMMAND Python3::Interpreter "${TRANSLATE_SCRIPT}" ${mode} "${input}" "${output}" ${run_WITH}
            --clang "${TRANSLATE_CLANG}" --depfile "${output}.d" -- ${arg_FLAGS} ${arg_INCLUDES}
        # CMake reads the names in a DEPFILE as relative to this folder.
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        DEPENDS "${input}" "${TRANSLATE_SCRIPT}" ${symbols} ${renames}
        DEPFILE "${output}.d"
        COMMENT "Translating ${input}"
        VERBATIM)
endfunction()

# A library with the functions through which translated code calls the ones that a header declares. LIKE_PS2 names the
# headers among those that it includes whose functions keep the PS2's rounding.
function(add_translated_bridge name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "HEADER;SYMBOLS" "INCLUDES;FLAGS;LINK;LIKE_PS2")
    list(TRANSFORM arg_LIKE_PS2 PREPEND "--like-ps2=")
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/${name}")
    add_library(${name} STATIC "${folder}/bridge.cpp")
    take_translated_number(${name} number)
    run_translation(bridge "${arg_HEADER}" "${folder}/bridge.cpp" ALSO "${folder}/renames.h"
        WITH --number ${number} --renames "${folder}/renames.h" ${arg_LIKE_PS2})
    set_target_properties(${name} PROPERTIES TRANSLATED_RENAMES "${folder}/renames.h")
    target_include_directories(${name} PRIVATE ${arg_INCLUDES})
    target_compile_options(${name} PRIVATE ${CHANGES_ROUNDING})
    target_link_libraries(${name} PUBLIC translated PRIVATE ${arg_LINK})
endfunction()

# A library with translated files.
function(add_translated_library name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "BRIDGE;SYMBOLS;STANDARD" "SOURCES;INCLUDES;FLAGS")
    if(NOT arg_STANDARD)
        set(arg_STANDARD gnu11)
    endif()
    add_library(${name} OBJECT)
    list(PREPEND arg_FLAGS -std=${arg_STANDARD})
    if(arg_BRIDGE)
        get_target_property(renames ${arg_BRIDGE} TRANSLATED_RENAMES)
        list(APPEND arg_FLAGS -include "${renames}")
    endif()
    foreach(source IN LISTS arg_SOURCES)
        take_translated_number(${name} number)
        get_filename_component(stem "${source}" NAME_WE)
        set(output "${CMAKE_CURRENT_BINARY_DIR}/${name}/${stem}.${number}.c")
        run_translation(code "${source}" "${output}" WITH --number ${number})
        target_sources(${name} PRIVATE "${output}")
    endforeach()
    target_link_libraries(${name} PRIVATE translated)
    # The original compiler didn't merge a multiplication and an addition into one operation, or assume that types never
    # alias. Warnings are about the original text, so the script has shown them.
    target_compile_options(${name} PRIVATE -std=${arg_STANDARD} ${CHANGES_ROUNDING} -ffp-contract=off
        -fno-strict-aliasing -fwrapv
        -fsigned-char -w -Werror=int-conversion -Werror=pointer-to-int-cast -Werror=int-to-pointer-cast
        -Werror=incompatible-pointer-types)
    if(arg_STANDARD STREQUAL "gnu89")
        target_compile_options(${name} PRIVATE -fgnu89-inline)
    endif()
    if(CHAIN_YANKER_SANITIZE STREQUAL "address")
        # Code for the PS2 compares with a pointer to the end of an array, which this reports although nothing reads
        # from there.
        target_compile_options(${name} PRIVATE -fno-sanitize=array-bounds)
    endif()
endfunction()

# What C++ code links with to include the headers that translated code shares with it.
function(add_translated_headers name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "HEADER;BRIDGE;SYMBOLS" "ROOTS;INCLUDES;FLAGS")
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/${name}")
    get_target_property(renames ${arg_BRIDGE} TRANSLATED_RENAMES)
    foreach(root IN LISTS arg_ROOTS)
        get_filename_component(root "${root}" ABSOLUTE)
        list(APPEND roots --root "${root}")
    endforeach()
    run_translation(view "${arg_HEADER}" "${folder}/${name}.h" WITH --renames "${renames}" ${roots})
    add_custom_target(${name}-files DEPENDS "${folder}/${name}.h")
    add_library(${name} INTERFACE)
    add_dependencies(${name} ${name}-files)
    target_include_directories(${name} INTERFACE "${folder}")
    target_link_libraries(${name} INTERFACE translated)
    # A C function returns Ps2Host::Address in the same way as the number in it.
    target_compile_options(${name} INTERFACE $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wno-return-type-c-linkage>)
endfunction()

# Adds translated libraries to a program or a library, and Ps2_AddTranslatedCode, which makes them ready.
function(add_translated_code target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "FROM")
    foreach(library IN LISTS arg_FROM)
        get_target_property(numbers ${library} TRANSLATED_FILES)
        list(APPEND names ${numbers})
        target_link_libraries(${target} PRIVATE ${library})
    endforeach()
    list(LENGTH names count)
    list(TRANSFORM names PREPEND "Ps2_file")
    list(JOIN names ", " declared)
    list(JOIN names ", &" listed)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/${target}-translated.cpp")
    file(CONFIGURE OUTPUT "${output}" @ONLY CONTENT [[
#include "ps2/translated.h"

extern "C" const Ps2TranslatedFile @declared@;
static const Ps2TranslatedFile* const kFiles[] = {&@listed@};

int Ps2_AddTranslatedCode(void) {
    return Ps2_AddTranslatedFiles(kFiles, @count@);
}
]])
    target_sources(${target} PRIVATE "${output}")
endfunction()
