# Header-only: everything you write goes in thread_pool.hpp.
prep_add_problem(
  NAME    queue_thread_pool
  SOURCES thread_pool.hpp
  TESTS   test_thread_pool.cpp
  LIBS    Threads::Threads
)
# With no .cpp in the library, CMake can't infer its language.
set_target_properties(queue_thread_pool PROPERTIES LINKER_LANGUAGE CXX)
