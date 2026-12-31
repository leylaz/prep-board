# Header-only: everything you write goes in broadcast_ring.hpp.
prep_add_problem(
  NAME    broadcast_ring
  SOURCES broadcast_ring.hpp
  TESTS   test_broadcast_ring.cpp
  LIBS    Threads::Threads
)
# With no .cpp in the library, CMake can't infer its language.
set_target_properties(broadcast_ring PROPERTIES LINKER_LANGUAGE CXX)
