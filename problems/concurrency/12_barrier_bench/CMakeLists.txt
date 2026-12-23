# The library and the timing driver are C11 + pthreads. The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    barriers
  SOURCES barriers.c
  TESTS   test_barriers.cpp
  LIBS    Threads::Threads
)
set_target_properties(barriers PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
# pthread_barrier_t, clock_gettime and sched_yield need POSIX on top of strict C11.
target_compile_definitions(barriers PRIVATE _POSIX_C_SOURCE=200809L)

# Timing run: a separate executable, not registered with CTest.
add_executable(barrier_bench_main bench_main.c)
set_target_properties(barrier_bench_main PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_definitions(barrier_bench_main PRIVATE _POSIX_C_SOURCE=200809L)
target_link_libraries(barrier_bench_main PRIVATE barriers)
prep_warnings(barrier_bench_main)
