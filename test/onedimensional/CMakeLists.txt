add_executable(PackingSolver_onedimensional_test)
target_sources(PackingSolver_onedimensional_test PRIVATE
    onedimensional_test.cpp
    milp_assignment_test.cpp
    tree_search_test.cpp
    sequential_value_correction_test.cpp
    column_generation_test.cpp
    dual_feasible_functions_test.cpp
    dynamic_programming_test.cpp
    knapsack_with_leftovers_test.cpp
    multiple_choice_knapsack_test.cpp
    multiplicity_enumeration_test.cpp
    reduction_test.cpp
    scaled_relaxation_test.cpp
    trivial_bound_test.cpp)
target_include_directories(PackingSolver_onedimensional_test PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(PackingSolver_onedimensional_test
    PackingSolver_onedimensional
    PackingSolver_algorithms
    Boost::filesystem
    GTest::gtest_main)
gtest_discover_tests(PackingSolver_onedimensional_test
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
