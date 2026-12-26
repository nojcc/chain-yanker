# A made-up program that checks what scripts/translate.py writes.
add_translated_bridge(harbour-bridge HEADER functions.h LIKE_PS2 compass.h SYMBOLS symbols.txt)
add_translated_library(harbour SOURCES harbour.c lighthouse.c BRIDGE harbour-bridge SYMBOLS symbols.txt
    INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}" FLAGS -include weather.h -Wall -Wextra -Wno-unused-function -Wno-null-pointer-subtraction -Wno-deprecated-non-prototype)
add_translated_headers(harbour-headers HEADER harbour.h ROOTS . BRIDGE harbour-bridge SYMBOLS symbols.txt)

add_executable(translate-test ../translate_test.cpp)
add_translated_code(translate-test FROM harbour-bridge harbour)
target_include_directories(translate-test PRIVATE "${PROJECT_SOURCE_DIR}/libps2host/tests")
target_link_libraries(translate-test PRIVATE harbour-headers SDL3::SDL3)
foreach(case lists arrays variables functions locals overrun structures sizes arguments host numbers macros floats
        doubles calls)
    add_test(NAME translate-test.${case} COMMAND translate-test ${case})
    set_tests_properties(translate-test.${case} PROPERTIES TIMEOUT 30)
endforeach()
