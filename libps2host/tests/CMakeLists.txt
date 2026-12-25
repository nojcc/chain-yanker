# add_cases(<program> <case>...) builds <program>.cpp and adds one test for each case.
function(add_cases program)
    add_executable(${program} ${program}.cpp)
    set_target_properties(${program} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_include_directories(${program} PRIVATE ../src)
    target_link_libraries(${program} PRIVATE libps2host SDL3::SDL3)
    foreach(case IN LISTS ARGN)
        add_test(NAME ${program}.${case} COMMAND ${program} ${case})
        set_tests_properties(${program}.${case} PROPERTIES TIMEOUT 60)
    endforeach()
endfunction()

add_cases(os_test order semaphores sleep stop)
add_cases(time_test rate pal late skip)
add_cases(video_test none scale shrink opacity save quit shape)
add_cases(graphics_test memory sprite depth texture palette alpha short-depth blend triangle addresses chain gif image broken
          display smooth textured-triangle)

# The same on a graphics card, in several resolutions. These are skipped where there is none that can do it.
function(add_graphics_card_cases program)
    foreach(case IN LISTS ARGN)
        string(REPLACE " " "." name "${case}")
        separate_arguments(arguments UNIX_COMMAND "${case}")
        add_test(NAME ${program}.card.${name} COMMAND ${program} ${arguments})
        set_tests_properties(${program}.card.${name} PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
    endforeach()
endfunction()

foreach(resolution 1 2 3 4)
    foreach(case sprite depth texture palette alpha short-depth blend triangle chain gif image smooth textured-triangle)
        add_graphics_card_cases(graphics_test "${case} ${resolution}")
    endforeach()
endforeach()
add_cases(graphics_card_test)
add_graphics_card_cases(graphics_card_test "same 1" "same 2" "same 3" "same 4" wide copy other-formats memory many window)

add_cases(vector_unit_test arithmetic numbers conversions integers memory jumps timing flags pairs functions random end
          chip)
add_cases(vif_test formats cycles masks places programs broken)
add_cases(input_test keyboard merge describe gamepad taps log)
add_cases(audio_test blocks replace streams mix volume device)
add_cases(voices_test memory repeat end pitch filters smoothing volume envelope)
add_cases(mpeg_test pictures pieces sizes colours broken)
add_cases(memory_card_test cards files names folders list times space safe format)
add_cases(record_test table calls summary strict)
set_tests_properties(record_test.summary PROPERTIES
    PASS_REGULAR_EXPRESSION "2  0x00000200  video       Second \\(0x7\\).*1  0x00000000  +Unknown \\(\\)")
set_tests_properties(record_test.strict PROPERTIES
    PASS_REGULAR_EXPRESSION "1  0x00000200  video       Second \\(0x7\\)"
    FAIL_REGULAR_EXPRESSION "failed:")
