# Part 9 is GNU assembler (.S, Intel syntax) for x86-64 System V. On other hosts only the
# C++ part is built.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64" AND NOT MSVC)
  enable_language(ASM)
  prep_add_problem(
    NAME    int_types
    SOURCES int_types.cpp int_types_asm.S
    TESTS   test_int_types.cpp test_int_types_asm.cpp test_dirty_args.S
  )
else()
  prep_add_problem(
    NAME    int_types
    SOURCES int_types.cpp
    TESTS   test_int_types.cpp
  )
endif()
