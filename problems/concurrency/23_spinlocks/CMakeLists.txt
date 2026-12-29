# The library and the timing driver are C11 + pthreads. The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    locks
  SOURCES locks.c
  TESTS   test_locks.cpp
  LIBS    Threads::Threads
)
set_target_properties(locks PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
# clock_gettime and sched_yield need POSIX on top of strict C11.
target_compile_definitions(locks PRIVATE _POSIX_C_SOURCE=200809L)

# Timing runs: separate executables, not registered with CTest.
add_executable(locks_bench_main bench_main.c)
set_target_properties(locks_bench_main PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_definitions(locks_bench_main PRIVATE _POSIX_C_SOURCE=200809L)
target_link_libraries(locks_bench_main PRIVATE locks)
prep_warnings(locks_bench_main)

add_executable(pause_bench_main pause_bench_main.c)
set_target_properties(pause_bench_main PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_definitions(pause_bench_main PRIVATE _POSIX_C_SOURCE=200809L)
target_link_libraries(pause_bench_main PRIVATE locks)
prep_warnings(pause_bench_main)
