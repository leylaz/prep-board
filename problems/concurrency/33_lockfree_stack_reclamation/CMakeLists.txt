# Header-only: each part is one header with its own library and test executable, so a part
# can be built and tested while the later ones are still stubs.
prep_add_problem(
  NAME    leaky_stack
  SOURCES leaky_stack.hpp
  TESTS   test_leaky_stack.cpp
  LIBS    Threads::Threads
)
prep_add_problem(
  NAME    tagged_stack
  SOURCES tagged_stack.hpp
  TESTS   test_tagged_stack.cpp
  LIBS    Threads::Threads
)
prep_add_problem(
  NAME    hazard_stack
  SOURCES hazard_stack.hpp
  TESTS   test_hazard_stack.cpp
  LIBS    Threads::Threads
)
# With no .cpp in the libraries, CMake can't infer their language.
set_target_properties(leaky_stack tagged_stack hazard_stack PROPERTIES LINKER_LANGUAGE CXX)
