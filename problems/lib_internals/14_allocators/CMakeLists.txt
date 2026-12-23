# The allocators are C11 (lfpool uses <stdatomic.h>). The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    allocators
  SOURCES allocators.c
  TESTS   test_allocators.cpp
  LIBS    Threads::Threads
)
set_target_properties(allocators PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
