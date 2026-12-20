tempo2_makefile_var(${CMAKE_CURRENT_SOURCE_DIR}/Makefile.am libsofa_la_SOURCES _sofa_str)
tempo2_filter_sources("${_sofa_str}" SOFA_SOURCES)

add_library(sofa SHARED ${SOFA_SOURCES})
set_target_properties(sofa PROPERTIES
  OUTPUT_NAME sofa
  VERSION 0.0.0
  SOVERSION 0)

# Upstream builds SOFA with -fno-second-underscore; tempo2 calls the
# routines as iau_xxx_ (single trailing underscore).
if(CMAKE_Fortran_COMPILER_ID STREQUAL "GNU")
  target_compile_options(sofa PRIVATE -fno-second-underscore)
endif()
target_link_libraries(sofa PRIVATE m)
