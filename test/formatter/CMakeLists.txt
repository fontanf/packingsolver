add_executable(PackingSolver_formatter_test)
target_sources(PackingSolver_formatter_test PRIVATE
    formatter_output_test.cpp)
target_include_directories(PackingSolver_formatter_test PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(PackingSolver_formatter_test
    PackingSolver_box
    PackingSolver_boxstacks
    PackingSolver_rectangle
    PackingSolver_rectangleguillotine
    PackingSolver_irregular
    PackingSolver_onedimensional
    PackingSolver_algorithms
    GTest::gtest_main)
gtest_discover_tests(PackingSolver_formatter_test
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
