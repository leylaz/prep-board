prep_add_problem(
  NAME    bounded_queue
  SOURCES false_sharing.cpp
  TESTS   test_bounded_queue.cpp
  LIBS    Threads::Threads
)

# Timing run: a separate executable, not registered with CTest.
add_executable(false_sharing_bench bench_main.cpp)
target_link_libraries(false_sharing_bench PRIVATE bounded_queue)
prep_warnings(false_sharing_bench)
