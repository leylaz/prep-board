# Builds everywhere: on non-Arm hosts sum_f32_neon falls back to the scalar loop.
# For the assembly table, cross-compile atomics.cpp by hand (see the README).
prep_add_problem(
  NAME    aarch64_atomics
  SOURCES atomics.cpp
  TESTS   test_atomics.cpp
  LIBS    Threads::Threads
)
