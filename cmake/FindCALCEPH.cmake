# Find the CALCEPH ephemeris library.
#
# Defines imported interface target TEMPO2_CALCEPH on success and sets
# CALCEPH_FOUND.

find_path(CALCEPH_INCLUDE_DIR
  NAMES calceph.h
  PATHS /usr/include /usr/local/include /opt/local/include)

find_library(CALCEPH_LIBRARY
  NAMES calceph
  PATHS /usr/lib /usr/lib64 /usr/local/lib /opt/local/lib)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(CALCEPH DEFAULT_MSG
  CALCEPH_INCLUDE_DIR CALCEPH_LIBRARY)

mark_as_advanced(CALCEPH_INCLUDE_DIR CALCEPH_LIBRARY)

if(CALCEPH_FOUND AND NOT TARGET TEMPO2_CALCEPH)
  add_library(TEMPO2_CALCEPH INTERFACE IMPORTED)
  target_include_directories(TEMPO2_CALCEPH INTERFACE "${CALCEPH_INCLUDE_DIR}")
  target_link_libraries(TEMPO2_CALCEPH INTERFACE "${CALCEPH_LIBRARY}")
endif()
