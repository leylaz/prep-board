# Helpers shared by every problem folder.

# Warnings for our own targets only (not GoogleTest).
function(prep_warnings target)
  if(NOT MSVC)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()

# prep_add_problem(
#   NAME    <name>            library target name, e.g. lru_cache
#   SOURCES <files...>        your solution sources
#   TESTS   <files...>        GoogleTest sources
#   [LIBS   <targets...>]     extra libraries (e.g. Threads::Threads)
# )
# Builds library <name>, test executable test_<name>, and registers each
# GoogleTest case with CTest under the prefix "<folder>." (e.g. "01_lru_cache.").
function(prep_add_problem)
  cmake_parse_arguments(P "" "NAME" "SOURCES;TESTS;LIBS" ${ARGN})
  get_filename_component(folder ${CMAKE_CURRENT_SOURCE_DIR} NAME)

  add_library(${P_NAME} ${P_SOURCES})
  target_include_directories(${P_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(${P_NAME} PUBLIC ${P_LIBS})
  prep_warnings(${P_NAME})

  add_executable(test_${P_NAME} ${P_TESTS})
  target_link_libraries(test_${P_NAME} PRIVATE ${P_NAME} GTest::gtest_main)
  prep_warnings(test_${P_NAME})

  gtest_discover_tests(test_${P_NAME}
    TEST_PREFIX "${folder}."
    PROPERTIES LABELS "${folder}" TIMEOUT 120
    DISCOVERY_MODE PRE_TEST)
endfunction()
