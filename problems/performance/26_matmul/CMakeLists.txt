# The library and the timing driver are C11. The unit test is C++ (GoogleTest).
prep_add_problem(
  NAME    matmul
  SOURCES matmul.c
  TESTS   test_matmul.cpp
)
set_target_properties(matmul PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)

# Timing run: a separate executable, not registered with CTest.
add_executable(matmul_bench_main bench_main.c)
set_target_properties(matmul_bench_main PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_definitions(matmul_bench_main PRIVATE _POSIX_C_SOURCE=200809L)
target_link_libraries(matmul_bench_main PRIVATE matmul m)
prep_warnings(matmul_bench_main)
