# C11. The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    hash_table
  SOURCES hash_table.c
  TESTS   test_hash_table.cpp
)
set_target_properties(hash_table PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
