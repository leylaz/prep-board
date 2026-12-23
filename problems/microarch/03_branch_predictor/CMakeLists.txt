prep_add_problem(
  NAME    branch_predictor
  SOURCES branch_predictor.cpp
  TESTS   test_branch_predictor.cpp
)

# Trace runner: a separate executable, not registered with CTest.
add_executable(bp_trace_runner trace_runner_main.cpp)
target_link_libraries(bp_trace_runner PRIVATE branch_predictor)
prep_warnings(bp_trace_runner)
