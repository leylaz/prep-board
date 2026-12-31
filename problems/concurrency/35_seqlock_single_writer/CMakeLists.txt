# Header-only: everything you write goes in seqlock.hpp.
prep_add_problem(
  NAME    seqlock
  SOURCES seqlock.hpp
  TESTS   test_seqlock.cpp
  LIBS    Threads::Threads
)
# With no .cpp in the library, CMake can't infer its language.
set_target_properties(seqlock PROPERTIES LINKER_LANGUAGE CXX)
