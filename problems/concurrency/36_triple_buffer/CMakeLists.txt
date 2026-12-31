# Header-only: everything you write goes in triple_buffer.hpp.
prep_add_problem(
  NAME    triple_buffer
  SOURCES triple_buffer.hpp
  TESTS   test_triple_buffer.cpp
  LIBS    Threads::Threads
)
# With no .cpp in the library, CMake can't infer its language.
set_target_properties(triple_buffer PROPERTIES LINKER_LANGUAGE CXX)
