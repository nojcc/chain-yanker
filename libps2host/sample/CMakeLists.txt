add_executable(ps2host_sample sample.cpp)
set_target_properties(ps2host_sample PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(ps2host_sample PRIVATE libps2host)

if(LIBPS2HOST_TESTS)
    add_test(NAME sample COMMAND ps2host_sample --headless --frames 60)
    set_tests_properties(sample PROPERTIES TIMEOUT 60)
endif()
