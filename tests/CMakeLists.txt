# Vendored gtest 1.7.0: only gtest-all.cc is compiled as a library; the test
# sources include <src/gtest_main.cc> directly (as in upstream Makefile.am).
add_library(gtest STATIC gtest-1.7.0/src/gtest-all.cc)
target_include_directories(gtest PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/gtest-1.7.0
  ${CMAKE_CURRENT_SOURCE_DIR}/gtest-1.7.0/include)
target_link_libraries(gtest PUBLIC Threads::Threads)

set(TEMPO2_TEST_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/test_data")

# Make sure tests load the freshly built libraries even when the user's
# environment has an older tempo2 in LD_LIBRARY_PATH (common with PSRSoft).
set(_t2_test_lib_dirs "${CMAKE_BINARY_DIR}:${CMAKE_BINARY_DIR}/sofa")
set(_t2_test_env "TEMPO2=${TEMPO2_TEST_RUNTIME}")
if(DEFINED ENV{LD_LIBRARY_PATH} AND NOT "$ENV{LD_LIBRARY_PATH}" STREQUAL "")
  list(APPEND _t2_test_env
    "LD_LIBRARY_PATH=${_t2_test_lib_dirs}:$ENV{LD_LIBRARY_PATH}")
else()
  list(APPEND _t2_test_env "LD_LIBRARY_PATH=${_t2_test_lib_dirs}")
endif()
if(DEFINED ENV{DYLD_LIBRARY_PATH} AND NOT "$ENV{DYLD_LIBRARY_PATH}" STREQUAL "")
  list(APPEND _t2_test_env
    "DYLD_LIBRARY_PATH=${_t2_test_lib_dirs}:$ENV{DYLD_LIBRARY_PATH}")
endif()

function(tempo2_add_test _name _lib)
  add_executable(${_name} ${_name}.C)
  target_compile_definitions(${_name} PRIVATE
    "TEST_DELTA=1e-9l"
    "DATDIR=\"${TEMPO2_TEST_DATA_DIR}\"")
  target_link_libraries(${_name} PRIVATE
    gtest ${_lib} Threads::Threads ${CMAKE_DL_LIBS})
  add_test(NAME ${_name} COMMAND ${_name})
  set_tests_properties(${_name} PROPERTIES
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    ENVIRONMENT "${_t2_test_env}")
endfunction()

# Read the test list from upstream tests/Makefile.am so new tests are picked
# up automatically.
tempo2_makefile_var(${CMAKE_CURRENT_SOURCE_DIR}/Makefile.am test_programs _test_programs)
separate_arguments(_test_list UNIX_COMMAND "${_test_programs}")
foreach(_test IN LISTS _test_list)
  if(_test STREQUAL "testTKfit")
    tempo2_add_test(${_test} t2toolkit_lib)
  else()
    tempo2_add_test(${_test} tempo2_lib)
  endif()
endforeach()
