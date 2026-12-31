# Header-only: everything you write goes in dwcas_stack.hpp.
prep_add_problem(
  NAME    dwcas_stack
  SOURCES dwcas_stack.hpp
  TESTS   test_dwcas_stack.cpp
  LIBS    Threads::Threads
)
# With no .cpp in the library, CMake can't infer its language.
set_target_properties(dwcas_stack PROPERTIES LINKER_LANGUAGE CXX)
# x86-64 needs -mcx16 before the compiler may use cmpxchg16b. Elsewhere atomic128.hpp may call libatomic.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
  target_compile_options(dwcas_stack PUBLIC -mcx16)
else()
  target_link_libraries(dwcas_stack PUBLIC atomic)
endif()
