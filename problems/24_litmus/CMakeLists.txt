# The tests and harness are C11 + pthreads. The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    litmus
  SOURCES litmus.c litmus_relaxed.c
  TESTS   test_litmus.cpp
  LIBS    Threads::Threads
)
set_target_properties(litmus PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_definitions(litmus PRIVATE _POSIX_C_SOURCE=200809L)

# Prints the outcome histogram of every test, yours and the relaxed ones. Not a CTest test.
add_executable(litmus_main litmus_main.c)
set_target_properties(litmus_main PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(litmus_main PRIVATE litmus)
prep_warnings(litmus_main)
