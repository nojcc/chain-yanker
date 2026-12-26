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
add_cases(rounding_test host console small scopes threads)
add_cases(time_test rate pal late skip)
add_cases(video_test none scale shrink opacity save quit shape)
add_cases(drawing_test rectangles triangles blend opacity depth textures meshes bends sizes)
# The same with a graphics card, which "same" compares with the processor. These are skipped where there is none that
# can do it.
foreach(case rectangles triangles blend opacity depth textures meshes bends sizes same window)
    add_test(NAME drawing_test.card.${case} COMMAND drawing_test ${case} card)
    set_tests_properties(drawing_test.card.${case} PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
endforeach()

add_cases(input_test keyboard merge describe gamepad taps log)
add_cases(audio_test blocks replace streams mix volume device)
add_cases(voices_test decode repeat settle end rate filters smoothing volume envelope words)
add_cases(memory_test parts more-main wild pointers outside functions missing frames full reused threads)
add_cases(mpeg_test pictures pieces sizes colours broken)
add_cases(memory_card_test cards files names folders list times space safe format)
add_cases(record_test table calls summary strict)
set_tests_properties(record_test.summary PROPERTIES
    PASS_REGULAR_EXPRESSION "2  0x00000200  video       Second \\(0x7\\).*1  0x00000000  +Unknown \\(\\)")
set_tests_properties(record_test.strict PROPERTIES
    PASS_REGULAR_EXPRESSION "1  0x00000200  video       Second \\(0x7\\)"
    FAIL_REGULAR_EXPRESSION "failed:")
