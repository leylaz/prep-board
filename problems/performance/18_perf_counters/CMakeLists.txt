# perf_event_open is Linux only. The library and the driver are C11. The unit test is C++ (GoogleTest).
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(STATUS "18_perf_counters: skipped (perf_event_open needs Linux)")
  return()
endif()

prep_add_problem(
  NAME    perf_counters
  SOURCES perf_counters.c
  TESTS   test_perf_counters.cpp
)
set_target_properties(perf_counters PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
# syscall(), ioctl() and aligned_alloc/posix_memalign need more than strict C11.
target_compile_definitions(perf_counters PRIVATE _GNU_SOURCE)

# Measurement run: a separate executable, not registered with CTest.
add_executable(perf_counters_main bench_main.c)
set_target_properties(perf_counters_main PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(perf_counters_main PRIVATE perf_counters)
prep_warnings(perf_counters_main)
