add_executable(chainyanker_sample sample.cpp)
set_target_properties(chainyanker_sample PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(chainyanker_sample PRIVATE libchainyanker)

if(LIBCHAINYANKER_TESTS)
    add_test(NAME sample COMMAND chainyanker_sample --headless --frames 60)
    set_tests_properties(sample PROPERTIES TIMEOUT 60)
endif()
