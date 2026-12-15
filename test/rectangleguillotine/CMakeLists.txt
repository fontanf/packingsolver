add_executable(PackingSolver_rectangleguillotine_test)
target_sources(PackingSolver_rectangleguillotine_test PRIVATE
    rectangleguillotine_test.cpp
    tree_search/waste_test.cpp
    tree_search/add_test.cpp
    tree_search/insertion_test.cpp
    tree_search/defect_test.cpp
    tree_search/cut_through_defect_test.cpp
    tree_search/trim_test.cpp
    tree_search/cut_thickness_test.cpp
    tree_search/integration_test.cpp
    tree_search/tree_search_test.cpp
    tree_search/cutting_cost_test.cpp
    tree_search/node_hash_test.cpp
    column_generation_strips_test.cpp
    sequential_feasibility_test.cpp
    sequential_strips_onedimensional_test.cpp
    tree_search_hypergraph_infinite_copies_test.cpp
    tree_search_hypergraph_test.cpp
    instance_cache_test.cpp
    milp_three_spaces_test.cpp
    milp_two_staged_test.cpp
    tree_search_maximal_spaces_test.cpp
    post_process_test.cpp
    reduction_test.cpp
    benders_decomposition_test.cpp)
target_include_directories(PackingSolver_rectangleguillotine_test PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(PackingSolver_rectangleguillotine_test
    PackingSolver_rectangleguillotine
    PackingSolver_algorithms
    TreeSearchSolver::treesearchsolver
    Boost::filesystem
    GTest::gtest_main)
gtest_discover_tests(PackingSolver_rectangleguillotine_test
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR})
