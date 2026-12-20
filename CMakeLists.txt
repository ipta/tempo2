cmake_minimum_required(VERSION 3.16)

# ---------------------------------------------------------------------------
# Version: read from configure.ac (upstream source of truth), with a
# fallback to tempo2.h so upstream version bumps are picked up automatically.
# ---------------------------------------------------------------------------
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/configure.ac" _tempo2_ac_init REGEX "^AC_INIT")
string(REGEX MATCH "\\[Tempo2\\],\\[([0-9][0-9.]*)\\]" _tempo2_ver_match "${_tempo2_ac_init}")
if(_tempo2_ver_match)
  set(TEMPO2_VERSION "${CMAKE_MATCH_1}")
else()
  file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/tempo2.h" _tempo2_h_ver REGEX "^#define TEMPO2_h_VER")
  string(REGEX MATCH "\"([^\"]+)\"" _tempo2_ver_match "${_tempo2_h_ver}")
  if(_tempo2_ver_match)
    set(TEMPO2_VERSION "${CMAKE_MATCH_1}")
  endif()
endif()
if(NOT TEMPO2_VERSION)
  message(FATAL_ERROR "Unable to determine TEMPO2 version from configure.ac or tempo2.h")
endif()

project(tempo2 VERSION ${TEMPO2_VERSION} LANGUAGES C CXX Fortran)

include(GNUInstallDirs)
include(CheckCXXSourceCompiles)
include(CheckLibraryExists)
include(FindPkgConfig QUIET)
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Tempo2Makefile.cmake)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  # Match upstream autotools default (-O2, no -DNDEBUG). -O3 triggers UB in
  # upstream code (e.g. gracefulBadFit crashes), so do not use CMake's -O3.
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
  set(CMAKE_C_FLAGS_RELEASE "-O2" CACHE STRING "C flags for Release" FORCE)
  set(CMAKE_CXX_FLAGS_RELEASE "-O2" CACHE STRING "C++ flags for Release" FORCE)
  set(CMAKE_Fortran_FLAGS_RELEASE "-O2" CACHE STRING "Fortran flags for Release" FORCE)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(TEMPO2_BUILD_PLUGINS "Build tempo2 plugins" ON)
option(TEMPO2_BUILD_TESTS "Build tempo2 tests" ON)
option(TEMPO2_ENABLE_OPENMP "Enable OpenMP support in calculate_bclt" ON)
option(TEMPO2_ENABLE_LAPACK "Enable LAPACK acceleration if found" ON)
option(TEMPO2_ENABLE_BLAS "Enable BLAS acceleration if found" ON)
option(TEMPO2_ENABLE_FLOAT128 "Use __float128 for longdouble (quadmath)" OFF)
option(TEMPO2_ENABLE_DEFAULT_QRFIT "Use QR fitter by default when available" ON)
option(TEMPO2_INSTALL_RUNTIME "Install T2runtime data files" OFF)

set(TEMPO2_PLUGIN_INSTALL_DIR "" CACHE PATH
  "Plugin install directory (if set, compiled in as TEMPO2_CONFIGURE_PLUG)")
if(TEMPO2_PLUGIN_INSTALL_DIR)
  set(TEMPO2_CONFIGURE_PLUG "${TEMPO2_PLUGIN_INSTALL_DIR}")
else()
  if(DEFINED ENV{TEMPO2} AND NOT "$ENV{TEMPO2}" STREQUAL "")
    set(TEMPO2_PLUGIN_INSTALL_DIR "$ENV{TEMPO2}/plugins")
  else()
    set(TEMPO2_PLUGIN_INSTALL_DIR "${CMAKE_INSTALL_PREFIX}/share/tempo2/plugins")
  endif()
endif()

set(TEMPO2_RUNTIME_INSTALL_DIR "" CACHE PATH
  "Install directory for T2runtime data (default: <prefix>/share/tempo2)")
if(NOT TEMPO2_RUNTIME_INSTALL_DIR)
  set(TEMPO2_RUNTIME_INSTALL_DIR "${CMAKE_INSTALL_PREFIX}/share/tempo2")
endif()

# ---------------------------------------------------------------------------
# T2ARCH / tempo2MachineType (same logic as configure.ac)
# ---------------------------------------------------------------------------
if(DEFINED ENV{LOGIN_ARCH} AND NOT "$ENV{LOGIN_ARCH}" STREQUAL "")
  set(_tempo2_t2arch "$ENV{LOGIN_ARCH}")
elseif(DEFINED ENV{OSTYPE} AND NOT "$ENV{OSTYPE}" STREQUAL "")
  set(_tempo2_t2arch "$ENV{OSTYPE}")
else()
  execute_process(COMMAND uname OUTPUT_VARIABLE _tempo2_t2arch
    OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()
set(TEMPO2_ARCH "${_tempo2_t2arch}" CACHE STRING "tempo2 machine type used in plugin filenames")

# ---------------------------------------------------------------------------
# Optional dependencies
# ---------------------------------------------------------------------------
# LAPACK / BLAS: find_package first, then fall back to versioned-only shared
# libraries (common on distributions without -dev symlinks).
set(TEMPO2_LAPACK_FOUND FALSE)
set(TEMPO2_BLAS_FOUND FALSE)
if(TEMPO2_ENABLE_LAPACK)
  find_package(LAPACK QUIET)
  if(LAPACK_FOUND AND LAPACK_LIBRARIES)
    set(TEMPO2_LAPACK_FOUND TRUE)
    set(TEMPO2_LAPACK_LIBS ${LAPACK_LIBRARIES})
  else()
    find_library(TEMPO2_LAPACK_LIBRARY
      NAMES lapack liblapack.so.3 liblapack.so.4 liblapack.so.5)
    if(TEMPO2_LAPACK_LIBRARY)
      set(TEMPO2_LAPACK_FOUND TRUE)
      set(TEMPO2_LAPACK_LIBS ${TEMPO2_LAPACK_LIBRARY})
    endif()
  endif()
endif()
if(TEMPO2_ENABLE_BLAS)
  find_package(BLAS QUIET)
  if(BLAS_FOUND AND BLAS_LIBRARIES)
    set(TEMPO2_BLAS_FOUND TRUE)
    set(TEMPO2_BLAS_LIBS ${BLAS_LIBRARIES})
  else()
    find_library(TEMPO2_BLAS_LIBRARY
      NAMES blas libblas.so.3 libblas.so.4 libblas.so.5)
    if(TEMPO2_BLAS_LIBRARY)
      set(TEMPO2_BLAS_FOUND TRUE)
      set(TEMPO2_BLAS_LIBS ${TEMPO2_BLAS_LIBRARY})
    endif()
  endif()
endif()

# OpenMP: only calculate_bclt.C uses it (see Makefile.am).
set(HAVE_OPENMP FALSE)
set(TEMPO2_OPENMP_FLAGS "")
if(TEMPO2_ENABLE_OPENMP)
  find_package(OpenMP COMPONENTS CXX QUIET)
  if(OpenMP_CXX_FOUND)
    set(HAVE_OPENMP TRUE)
    separate_arguments(TEMPO2_OPENMP_FLAGS UNIX_COMMAND "${OpenMP_CXX_FLAGS}")
  endif()
endif()

# __float128 support
set(HAVE_FLOAT128 FALSE)
set(TEMPO2_QUADMATH_LIBRARY "")
if(TEMPO2_ENABLE_FLOAT128)
  find_library(TEMPO2_QUADMATH_LIBRARY quadmath)
  if(TEMPO2_QUADMATH_LIBRARY)
    set(CMAKE_REQUIRED_LIBRARIES ${TEMPO2_QUADMATH_LIBRARY})
    check_cxx_source_compiles("
      #include <quadmath.h>
      int main() { __float128 x = 1.0Q; return (int)cosq(x); }
    " TEMPO2_HAVE_FLOAT128)
    unset(CMAKE_REQUIRED_LIBRARIES)
    if(TEMPO2_HAVE_FLOAT128)
      set(HAVE_FLOAT128 TRUE)
    endif()
  endif()
  if(NOT HAVE_FLOAT128)
    message(WARNING "float128 requested but __float128/quadmath not available; using long double")
  endif()
endif()

# GSL
set(TEMPO2_GSL_FOUND FALSE)
if(PKG_CONFIG_FOUND)
  pkg_check_modules(_T2_GSL QUIET IMPORTED_TARGET gsl>=1.11)
endif()
if(_T2_GSL_FOUND)
  add_library(TEMPO2_GSL INTERFACE IMPORTED)
  target_link_libraries(TEMPO2_GSL INTERFACE PkgConfig::_T2_GSL)
  set(TEMPO2_GSL_FOUND TRUE)
else()
  find_path(GSL_INCLUDE_DIR gsl/gsl_math.h)
  find_library(GSL_LIBRARY gsl)
  find_library(GSL_CBLAS_LIBRARY gslcblas)
  if(GSL_INCLUDE_DIR AND GSL_LIBRARY)
    add_library(TEMPO2_GSL INTERFACE IMPORTED)
    target_include_directories(TEMPO2_GSL INTERFACE "${GSL_INCLUDE_DIR}")
    target_link_libraries(TEMPO2_GSL INTERFACE "${GSL_LIBRARY}" "${GSL_CBLAS_LIBRARY}")
    set(TEMPO2_GSL_FOUND TRUE)
  endif()
endif()

# FFTW3
set(TEMPO2_FFTW3_FOUND FALSE)
if(PKG_CONFIG_FOUND)
  pkg_check_modules(_T2_FFTW3 QUIET IMPORTED_TARGET fftw3)
endif()
if(_T2_FFTW3_FOUND)
  add_library(TEMPO2_FFTW3 INTERFACE IMPORTED)
  target_link_libraries(TEMPO2_FFTW3 INTERFACE PkgConfig::_T2_FFTW3)
  set(TEMPO2_FFTW3_FOUND TRUE)
else()
  find_path(FFTW3_INCLUDE_DIR fftw3.h)
  find_library(FFTW3_LIBRARY fftw3)
  if(FFTW3_INCLUDE_DIR AND FFTW3_LIBRARY)
    add_library(TEMPO2_FFTW3 INTERFACE IMPORTED)
    target_include_directories(TEMPO2_FFTW3 INTERFACE "${FFTW3_INCLUDE_DIR}")
    target_link_libraries(TEMPO2_FFTW3 INTERFACE "${FFTW3_LIBRARY}")
    set(TEMPO2_FFTW3_FOUND TRUE)
  endif()
endif()

# CFITSIO
set(TEMPO2_CFITSIO_FOUND FALSE)
if(PKG_CONFIG_FOUND)
  pkg_check_modules(_T2_CFITSIO QUIET IMPORTED_TARGET cfitsio)
endif()
if(_T2_CFITSIO_FOUND)
  add_library(TEMPO2_CFITSIO INTERFACE IMPORTED)
  target_link_libraries(TEMPO2_CFITSIO INTERFACE PkgConfig::_T2_CFITSIO)
  set(TEMPO2_CFITSIO_FOUND TRUE)
else()
  find_path(CFITSIO_INCLUDE_DIR fitsio.h)
  find_library(CFITSIO_LIBRARY cfitsio)
  if(CFITSIO_INCLUDE_DIR AND CFITSIO_LIBRARY)
    add_library(TEMPO2_CFITSIO INTERFACE IMPORTED)
    target_include_directories(TEMPO2_CFITSIO INTERFACE "${CFITSIO_INCLUDE_DIR}")
    target_link_libraries(TEMPO2_CFITSIO INTERFACE "${CFITSIO_LIBRARY}")
    set(TEMPO2_CFITSIO_FOUND TRUE)
  endif()
endif()

# PGPLOT
find_package(PGPLOT QUIET)

# CALCEPH
find_package(CALCEPH QUIET)
set(TEMPO2_CALCEPH_FOUND ${CALCEPH_FOUND})

# QD (optional, only linked into tempo2 executable like upstream)
find_path(QD_INCLUDE_DIR qd/qd_real.h HINTS ENV QDINSTALL PATH_SUFFIXES include)
find_library(QD_LIBRARY qd HINTS ENV QDINSTALL PATH_SUFFIXES lib)
set(TEMPO2_QD_FOUND FALSE)
if(QD_INCLUDE_DIR AND QD_LIBRARY)
  set(TEMPO2_QD_FOUND TRUE)
endif()

find_package(Threads QUIET)

# ---------------------------------------------------------------------------
# Generated configuration / headers
# ---------------------------------------------------------------------------
set(PACKAGE_STRING "Tempo2 ${PROJECT_VERSION}")
set(QR_DEFAULT ${TEMPO2_ENABLE_DEFAULT_QRFIT})
set(HAVE_LAPACK ${TEMPO2_LAPACK_FOUND})
set(HAVE_BLAS ${TEMPO2_BLAS_FOUND})
set(HAVE_CALCEPH ${TEMPO2_CALCEPH_FOUND})
set(HAVE_PGPLOT ${PGPLOT_FOUND})
set(HAVE_FFTW3 ${TEMPO2_FFTW3_FOUND})
set(HAVE_CFITSIO ${TEMPO2_CFITSIO_FOUND})
set(HAVE_GSL ${TEMPO2_GSL_FOUND})

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/tempo2-config.h.in
  ${CMAKE_CURRENT_BINARY_DIR}/config.h @ONLY)

if(HAVE_FLOAT128)
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/TKlongdouble.float128.h
    ${CMAKE_CURRENT_BINARY_DIR}/TKlongdouble.h COPYONLY)
else()
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/TKlongdouble.ld.h
    ${CMAKE_CURRENT_BINARY_DIR}/TKlongdouble.h COPYONLY)
endif()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cholesky.h
  ${CMAKE_CURRENT_BINARY_DIR}/TKcholesky.h COPYONLY)

# Interface target carrying the shared build configuration (include dirs,
# HAVE_CONFIG_H, float128 quadmath dependency) for all tempo2 targets.
add_library(tempo2_build INTERFACE)
target_include_directories(tempo2_build INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_BINARY_DIR})
target_compile_definitions(tempo2_build INTERFACE HAVE_CONFIG_H)
if(HAVE_FLOAT128)
  target_link_libraries(tempo2_build INTERFACE ${TEMPO2_QUADMATH_LIBRARY})
endif()

# ---------------------------------------------------------------------------
# Build-time generated files: enum_str.{h,C} and t2help.h
# ---------------------------------------------------------------------------
add_executable(convertxt convertxt.c)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/enum_str.h ${CMAKE_CURRENT_BINARY_DIR}/enum_str.C
  COMMAND bash -c "bash '${CMAKE_CURRENT_SOURCE_DIR}/extract_enums.sh' < '${CMAKE_CURRENT_SOURCE_DIR}/tempo2.h'"
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/extract_enums.sh ${CMAKE_CURRENT_SOURCE_DIR}/tempo2.h
  COMMENT "Generating enum_str.h and enum_str.C"
  VERBATIM)

add_custom_command(
  OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/t2help.h
  COMMAND bash -c "'$<TARGET_FILE:convertxt>' '${CMAKE_CURRENT_SOURCE_DIR}/help.txt' help_txt > '${CMAKE_CURRENT_BINARY_DIR}/t2help.h' && '$<TARGET_FILE:convertxt>' '${CMAKE_CURRENT_SOURCE_DIR}/help_extra.txt' help_extra_txt >> '${CMAKE_CURRENT_BINARY_DIR}/t2help.h'"
  DEPENDS convertxt ${CMAKE_CURRENT_SOURCE_DIR}/help.txt ${CMAKE_CURRENT_SOURCE_DIR}/help_extra.txt
  COMMENT "Generating t2help.h"
  VERBATIM)

# ---------------------------------------------------------------------------
# SOFA
# ---------------------------------------------------------------------------
add_subdirectory(sofa)

# ---------------------------------------------------------------------------
# Source lists parsed from upstream Makefile.am (keeps in sync automatically)
# ---------------------------------------------------------------------------
tempo2_makefile_var(${CMAKE_CURRENT_SOURCE_DIR}/Makefile.am libtempo2_la_SOURCES _t2_src_str)
tempo2_filter_sources("${_t2_src_str}" TEMPO2_LIB_SOURCES)
list(REMOVE_ITEM TEMPO2_LIB_SOURCES enum_str.C)
list(APPEND TEMPO2_LIB_SOURCES
  ${CMAKE_CURRENT_BINARY_DIR}/enum_str.C
  ${CMAKE_CURRENT_BINARY_DIR}/enum_str.h
  ${CMAKE_CURRENT_BINARY_DIR}/t2help.h)

tempo2_makefile_var(${CMAKE_CURRENT_SOURCE_DIR}/Makefile.am libt2toolkit_la_SOURCES _tk_src_str)
tempo2_filter_sources("${_tk_src_str}" T2TOOLKIT_SOURCES)

tempo2_makefile_var(${CMAKE_CURRENT_SOURCE_DIR}/Makefile.am libtempo2pred_la_SOURCES _pred_src_str)
tempo2_filter_sources("${_pred_src_str}" TEMPO2PRED_SOURCES)
list(REMOVE_ITEM TEMPO2PRED_SOURCES enum_str.C)
list(APPEND TEMPO2PRED_SOURCES
  ${CMAKE_CURRENT_BINARY_DIR}/enum_str.C
  ${CMAKE_CURRENT_BINARY_DIR}/enum_str.h)

# ---------------------------------------------------------------------------
# libtempo2
# ---------------------------------------------------------------------------
if(HAVE_OPENMP)
  set_source_files_properties(calculate_bclt.C PROPERTIES
    COMPILE_OPTIONS "${TEMPO2_OPENMP_FLAGS}"
    COMPILE_DEFINITIONS "HAVE_OPENMP")
endif()

add_library(tempo2_lib SHARED ${TEMPO2_LIB_SOURCES})
set_target_properties(tempo2_lib PROPERTIES
  OUTPUT_NAME tempo2
  VERSION 2.0.0
  SOVERSION 2)
target_link_libraries(tempo2_lib PUBLIC tempo2_build)
target_link_libraries(tempo2_lib PRIVATE
  sofa ${CMAKE_DL_LIBS} m)
if(HAVE_OPENMP)
  target_link_options(tempo2_lib PRIVATE ${TEMPO2_OPENMP_FLAGS})
endif()
if(TEMPO2_LAPACK_FOUND)
  target_link_libraries(tempo2_lib PRIVATE ${TEMPO2_LAPACK_LIBS})
endif()
if(TEMPO2_BLAS_FOUND)
  target_link_libraries(tempo2_lib PRIVATE ${TEMPO2_BLAS_LIBS})
endif()
if(TEMPO2_CALCEPH_FOUND)
  target_link_libraries(tempo2_lib PRIVATE TEMPO2_CALCEPH)
endif()

# ---------------------------------------------------------------------------
# libt2toolkit
# ---------------------------------------------------------------------------
add_library(t2toolkit_lib SHARED ${T2TOOLKIT_SOURCES})
set_target_properties(t2toolkit_lib PROPERTIES
  OUTPUT_NAME t2toolkit
  VERSION 1.0.1
  SOVERSION 1)
target_link_libraries(t2toolkit_lib PUBLIC tempo2_build)
target_link_libraries(t2toolkit_lib PRIVATE m)
if(TEMPO2_LAPACK_FOUND)
  target_link_libraries(t2toolkit_lib PRIVATE ${TEMPO2_LAPACK_LIBS})
endif()
if(TEMPO2_BLAS_FOUND)
  target_link_libraries(t2toolkit_lib PRIVATE ${TEMPO2_BLAS_LIBS})
endif()

# ---------------------------------------------------------------------------
# libtempo2pred
# ---------------------------------------------------------------------------
add_library(tempo2pred_lib SHARED ${TEMPO2PRED_SOURCES})
set_target_properties(tempo2pred_lib PROPERTIES
  OUTPUT_NAME tempo2pred
  VERSION 1.0.1
  SOVERSION 1)
target_link_libraries(tempo2pred_lib PUBLIC tempo2_build)
target_link_libraries(tempo2pred_lib PRIVATE m)

# ---------------------------------------------------------------------------
# Executables
# ---------------------------------------------------------------------------
add_executable(tempo2 tempo2.C)
target_link_libraries(tempo2 PRIVATE tempo2_lib sofa ${CMAKE_DL_LIBS} m)
if(TEMPO2_QD_FOUND)
  target_include_directories(tempo2 PRIVATE "${QD_INCLUDE_DIR}")
  target_link_libraries(tempo2 PRIVATE "${QD_LIBRARY}")
endif()

add_executable(getPeriod getPeriod.C)
target_link_libraries(getPeriod PRIVATE tempo2pred_lib)

# ---------------------------------------------------------------------------
# Plugins and tests
# ---------------------------------------------------------------------------
if(TEMPO2_BUILD_PLUGINS)
  add_subdirectory(plugin)
endif()

if(TEMPO2_BUILD_TESTS)
  enable_testing()
  set(TEMPO2_TEST_RUNTIME "${CMAKE_CURRENT_SOURCE_DIR}/T2runtime" CACHE PATH
    "TEMPO2 runtime directory used when running tests")
  add_subdirectory(tests)
endif()

# ---------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------
install(TARGETS tempo2 getPeriod
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS sofa tempo2_lib t2toolkit_lib tempo2pred_lib
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})

install(FILES tempo2.h GWsim.h t2fit.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES TKfit.h TKrobust.h TKmatrix.h T2toolkit.h TKsvd.h TKlog.h
  ${CMAKE_CURRENT_BINARY_DIR}/TKcholesky.h
  ${CMAKE_CURRENT_BINARY_DIR}/TKlongdouble.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES tempo2pred.h tempo2pred_int.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

if(TEMPO2_INSTALL_RUNTIME)
  install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/T2runtime/
    DESTINATION "${TEMPO2_RUNTIME_INSTALL_DIR}")
endif()
