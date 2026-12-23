# C11 + pthreads. The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    rwseq
  SOURCES rwseq.c
  TESTS   test_rwseq.cpp
  LIBS    Threads::Threads
)
set_target_properties(rwseq PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_definitions(rwseq PRIVATE _POSIX_C_SOURCE=200809L)
