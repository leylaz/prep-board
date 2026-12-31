# Header-only: everything you write goes in mpmc_queue.hpp.
prep_add_problem(
  NAME    mpmc_queue
  SOURCES mpmc_queue.hpp
  TESTS   test_mpmc_queue.cpp
  LIBS    Threads::Threads
)
# With no .cpp in the library, CMake can't infer its language.
set_target_properties(mpmc_queue PROPERTIES LINKER_LANGUAGE CXX)
