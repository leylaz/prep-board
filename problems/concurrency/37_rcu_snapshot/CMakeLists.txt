# Header-only: everything you write goes in rcu_cell.hpp.
prep_add_problem(
  NAME    rcu_cell
  SOURCES rcu_cell.hpp
  TESTS   test_rcu_cell.cpp
  LIBS    Threads::Threads
)
# With no .cpp in the library, CMake can't infer its language.
set_target_properties(rcu_cell PROPERTIES LINKER_LANGUAGE CXX)
