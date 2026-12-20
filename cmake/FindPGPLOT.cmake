# Find PGPLOT (Fortran plotting library and its C wrapper cpgplot).
#
# Mirrors the upstream SWIN_LIB_PGPLOT detection: uses PGPLOT_DIR if set,
# links cpgplot + pgplot (+ X11 when available) and the Fortran runtime.
#
# Defines imported interface target TEMPO2_PGPLOT on success and sets
# PGPLOT_FOUND.

find_path(PGPLOT_INCLUDE_DIR
  NAMES cpgplot.h
  HINTS ENV PGPLOT_DIR
  PATHS /usr/include /usr/local/include /opt/local/include)

find_library(PGPLOT_CPGPLOT_LIBRARY
  NAMES cpgplot
  HINTS ENV PGPLOT_DIR
  PATHS /usr/lib /usr/lib64 /usr/local/lib /opt/local/lib)

find_library(PGPLOT_PGPLOT_LIBRARY
  NAMES pgplot
  HINTS ENV PGPLOT_DIR
  PATHS /usr/lib /usr/lib64 /usr/local/lib /opt/local/lib)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(PGPLOT DEFAULT_MSG
  PGPLOT_INCLUDE_DIR PGPLOT_CPGPLOT_LIBRARY PGPLOT_PGPLOT_LIBRARY)

mark_as_advanced(PGPLOT_INCLUDE_DIR PGPLOT_CPGPLOT_LIBRARY PGPLOT_PGPLOT_LIBRARY)

if(PGPLOT_FOUND AND NOT TARGET TEMPO2_PGPLOT)
  add_library(TEMPO2_PGPLOT INTERFACE IMPORTED)
  target_include_directories(TEMPO2_PGPLOT INTERFACE "${PGPLOT_INCLUDE_DIR}")
  set(_pgplot_libs "${PGPLOT_CPGPLOT_LIBRARY}" "${PGPLOT_PGPLOT_LIBRARY}")
  find_package(X11 QUIET)
  if(X11_FOUND AND TARGET X11::X11)
    list(APPEND _pgplot_libs X11::X11)
  endif()
  # PGPLOT is a Fortran library; make sure the Fortran runtime is linked.
  if(CMAKE_Fortran_IMPLICIT_LINK_LIBRARIES)
    list(APPEND _pgplot_libs ${CMAKE_Fortran_IMPLICIT_LINK_LIBRARIES})
  endif()
  target_link_libraries(TEMPO2_PGPLOT INTERFACE ${_pgplot_libs})
endif()
