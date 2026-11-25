# C11 + pthreads. The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    thread_pool
  SOURCES thread_pool.c
  TESTS   test_thread_pool.cpp
  LIBS    Threads::Threads
)
set_target_properties(thread_pool PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_definitions(thread_pool PRIVATE _POSIX_C_SOURCE=200809L)
