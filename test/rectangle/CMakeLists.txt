add_executable(PackingSolver_rectangle_test)
target_sources(PackingSolver_rectangle_test PRIVATE
    rectangle_test.cpp
    benders_decomposition_test.cpp
    benders_decomposition_contiguity_test.cpp
    onedimentional_contiguity_sweep_test.cpp
    tree_search_packing_classes_test.cpp
    item_subset_incompatibility_test.cpp
    conservative_scales_test.cpp
    dual_feasible_functions_test.cpp
    bar_relaxation_test.cpp
    column_generation_test.cpp
    reduction_test.cpp
    sequential_feasibility_test.cpp
    sequential_value_correction_test.cpp
    tree_search/test.cpp
    tree_search/defects_test.cpp
    tree_search/unloading_test.cpp
    tree_search/integration_test.cpp
    tree_search/tree_search_test.cpp
    tree_search/tree_search_maximal_spaces_test.cpp
    algorithm_formatter_test.cpp
)
target_include_directories(PackingSolver_rectangle_test PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(PackingSolver_rectangle_test
    PackingSolver_rectangle
    PackingSolver_algorithms
    Boost::filesystem
    GTest::gtest_main)
gtest_discover_tests(PackingSolver_rectangle_test
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
