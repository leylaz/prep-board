# Header-only: everything you write goes in lazy.hpp.
prep_add_problem(
  NAME    lazy
  SOURCES lazy.hpp
  TESTS   test_lazy.cpp
  LIBS    Threads::Threads
)
# With no .cpp in the library, CMake can't infer its language.
set_target_properties(lazy PROPERTIES LINKER_LANGUAGE CXX)
