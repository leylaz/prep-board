# The allocator is C11. The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    heap
  SOURCES heap.c my_alloc.c
  TESTS   test_heap.cpp
)
set_target_properties(heap PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
