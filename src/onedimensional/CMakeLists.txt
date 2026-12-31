find_package(Threads)
add_library(PackingSolver_onedimensional)
target_sources(PackingSolver_onedimensional PRIVATE
    instance.cpp
    instance_builder.cpp
    solution.cpp
    solution_builder.cpp
    algorithm_formatter.cpp
    optimize.cpp
    dual_feasible_functions.cpp
    dynamic_programming.cpp
    knapsack_with_leftovers.cpp
    milp_assignment.cpp
    multiple_choice_knapsack.cpp
    multiplicity_enumeration.cpp
    post_process.cpp
    reduction.cpp
    tree_search.cpp
    scaled_relaxation.cpp
    trivial_bound.cpp)
target_include_directories(PackingSolver_onedimensional PUBLIC
    ${PROJECT_SOURCE_DIR}/include)
target_include_directories(PackingSolver_onedimensional PRIVATE
    ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(PackingSolver_onedimensional PUBLIC
    PackingSolver_algorithms
    TreeSearchSolver::treesearchsolver
    MathOptSolversCMake::mathopt
    SubsetSumSolver::dynamic_programming_bellman
    MultipleChoiceKnapsackSolver::dynamic_programming_primal_dual
    Threads::Threads)
# Resource limits: the portable RSS reader in
# include/packingsolver/algorithms/thread_pool.hpp uses GetProcessMemoryInfo on
# Windows, which lives in psapi.
if (WIN32)
    target_link_libraries(PackingSolver_onedimensional PUBLIC psapi)
endif()
add_library(PackingSolver::onedimensional ALIAS PackingSolver_onedimensional)

if(PACKINGSOLVER_BUILD_MAIN)
  add_executable(PackingSolver_onedimensional_main)
  target_sources(PackingSolver_onedimensional_main PRIVATE
      main.cpp)
  target_link_libraries(PackingSolver_onedimensional_main PUBLIC
      PackingSolver_onedimensional
      Boost::program_options
      Boost::filesystem)
  set_target_properties(PackingSolver_onedimensional_main PROPERTIES OUTPUT_NAME "packingsolver_onedimensional")
  install(TARGETS PackingSolver_onedimensional_main)
endif()
