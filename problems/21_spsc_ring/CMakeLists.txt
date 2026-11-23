prep_add_problem(
  NAME    spsc
  SOURCES spinlock.cpp
  TESTS   test_spsc.cpp
  LIBS    Threads::Threads
)
