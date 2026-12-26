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
add_cases(graphics_test memory formats broken display sprite depth short-depth short-colour marks alpha blend
          triangle shading fog lines texture texture-formats upper-bits region own-texture palette smooth
          textured-triangle chain image copy-out copy-inside gif)

add_cases(drawing_test rectangles triangles blend opacity depth textures sizes)
# The same with a graphics card, which "same" compares with the processor. These are skipped where there is none that
# can do it.
foreach(case rectangles triangles blend opacity depth textures sizes same window)
    add_test(NAME drawing_test.card.${case} COMMAND drawing_test ${case} card)
    set_tests_properties(drawing_test.card.${case} PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
endforeach()

# Cases that need a graphics card. These are skipped where there is none that can do it.
function(add_graphics_card_cases program)
    foreach(case IN LISTS ARGN)
        string(REPLACE " " "." name "${case}")
        separate_arguments(arguments UNIX_COMMAND "${case}")
        add_test(NAME ${program}.card.${name} COMMAND ${program} ${arguments})
        set_tests_properties(${program}.card.${name} PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
    endforeach()
endfunction()

# Everything that draws, in several resolutions.
add_graphics_card_cases(graphics_test "all 1" "all 2" "all 3" "all 4")
add_cases(graphics_card_test)
add_graphics_card_cases(graphics_card_test "same 1" "same 2" "same 3" "same 4" wide copy opacity other-formats
                        memory many)

add_cases(input_test keyboard merge describe gamepad taps log)
add_cases(audio_test blocks replace streams mix volume device)
add_cases(voices_test memory repeat end pitch filters smoothing volume envelope)
add_cases(memory_test parts mirrors more-main wild pointers outside functions missing frames full reused threads)
add_cases(mpeg_test pictures pieces sizes colours broken)
add_cases(memory_card_test cards files names folders list times space safe format)
add_cases(record_test table calls summary strict)
set_tests_properties(record_test.summary PROPERTIES
    PASS_REGULAR_EXPRESSION "2  0x00000200  video       Second \\(0x7\\).*1  0x00000000  +Unknown \\(\\)")
set_tests_properties(record_test.strict PROPERTIES
    PASS_REGULAR_EXPRESSION "1  0x00000200  video       Second \\(0x7\\)"
    FAIL_REGULAR_EXPRESSION "failed:")
