# The library and the timing driver are C11. The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    latency_bench
  SOURCES latency_bench.c
  TESTS   test_latency_bench.cpp
)
set_target_properties(latency_bench PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
# clock_gettime(CLOCK_MONOTONIC) needs POSIX on top of strict C11.
target_compile_definitions(latency_bench PRIVATE _POSIX_C_SOURCE=200809L)

# Timing run: a separate executable, not registered with CTest.
add_executable(latency_bench_main bench_main.c)
set_target_properties(latency_bench_main PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(latency_bench_main PRIVATE latency_bench)
prep_warnings(latency_bench_main)
