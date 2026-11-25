# The library and the timing driver are C11. The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    mem
  SOURCES mem.c
  TESTS   test_mem.cpp
)
set_target_properties(mem PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
# Without this, GCC can recognize your copy loop and replace it with a call to memcpy.
target_compile_options(mem PRIVATE -fno-builtin)
if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
  target_compile_options(mem PRIVATE -fno-tree-loop-distribute-patterns)
endif()

# Timing run: a separate executable, not registered with CTest.
add_executable(mem_bench_main bench_main.c)
set_target_properties(mem_bench_main PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_definitions(mem_bench_main PRIVATE _POSIX_C_SOURCE=200809L)
target_link_libraries(mem_bench_main PRIVATE mem)
prep_warnings(mem_bench_main)
