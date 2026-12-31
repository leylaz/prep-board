cmake_minimum_required(VERSION 3.25)
project(prep_board LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ENABLE_SANITIZERS "Build with AddressSanitizer + UndefinedBehaviorSanitizer" OFF)
option(ENABLE_TSAN "Build with ThreadSanitizer (for 09_barrier, 12_barrier_bench, 14_allocators, 20_bounded_queue, 21_spsc_ring, 23_spinlocks, 24_litmus, 27_rwlock_seqlock, 28_thread_pool, 32_queue_thread_pool, 33_lockfree_stack_reclamation, 34_double_checked_locking, 35_seqlock_single_writer, 36_triple_buffer, 37_rcu_snapshot, 38_broadcast_ring, 39_mpmc_queue and 40_double_width_cas)" OFF)

if(ENABLE_SANITIZERS AND ENABLE_TSAN)
  message(FATAL_ERROR "ENABLE_SANITIZERS and ENABLE_TSAN cannot be combined (ASan and TSan are mutually exclusive)")
endif()

# Sanitizers apply to everything, GoogleTest included, so instrumentation is consistent.
if(ENABLE_SANITIZERS)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()
if(ENABLE_TSAN)
  add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
  add_link_options(-fsanitize=thread)
endif()

# ---- GoogleTest (fetched, no system install) -------------------------------
include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()
include(GoogleTest)
find_package(Threads REQUIRED)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(PrepBoard)

# ---- Problems: every problems/<category>/<NN_name>/ with a CMakeLists.txt ---
file(GLOB problem_dirs LIST_DIRECTORIES true ${CMAKE_CURRENT_SOURCE_DIR}/problems/*/*)
list(SORT problem_dirs)
foreach(dir IN LISTS problem_dirs)
  if(IS_DIRECTORY ${dir} AND EXISTS ${dir}/CMakeLists.txt)
    add_subdirectory(${dir})
  endif()
endforeach()
