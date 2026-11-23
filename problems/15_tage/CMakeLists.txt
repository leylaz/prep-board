# TAGE builds on problem 03's Predictor interface, Gshare and trace runner.
prep_add_problem(
  NAME    tage
  SOURCES tage.cpp
  TESTS   test_tage.cpp
  LIBS    branch_predictor
)

# Trace runner: gshare against TAGE on a text trace. Not registered with CTest.
add_executable(tage_trace_runner tage_trace_main.cpp)
target_link_libraries(tage_trace_runner PRIVATE tage)
prep_warnings(tage_trace_runner)
