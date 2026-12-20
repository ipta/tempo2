set(TEMPO2_PLUGIN_LISTS ${CMAKE_CURRENT_SOURCE_DIR}/plugin_lists)

# tempo2_add_plugin_list(<list-file> [dependency targets...])
# Reads plugin_lists/<list-file> and creates one MODULE target per plugin,
# named/output as <name>_<arch>_<plug|splug>.t2 (matching upstream).
function(tempo2_add_plugin_list _listfile)
  set(_deps ${ARGN})
  file(STRINGS "${TEMPO2_PLUGIN_LISTS}/${_listfile}" _entries)
  foreach(_entry IN LISTS _entries)
    string(STRIP "${_entry}" _entry)
    if(_entry STREQUAL "" OR _entry MATCHES "^#")
      continue()
    endif()
    if(NOT _entry MATCHES "^(.+)_(s?plug)\\.C$")
      message(WARNING "tempo2: cannot parse plugin entry '${_entry}' in ${_listfile}")
      continue()
    endif()
    set(_name "${CMAKE_MATCH_1}")
    set(_type "${CMAKE_MATCH_2}")
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_entry}")
      message(WARNING "tempo2: plugin source ${_entry} listed in ${_listfile} does not exist; skipping")
      continue()
    endif()
    set(_target "${_name}_${TEMPO2_ARCH}_${_type}")
    add_library(${_target} MODULE "${CMAKE_CURRENT_SOURCE_DIR}/${_entry}")
    set_target_properties(${_target} PROPERTIES
      PREFIX ""
      SUFFIX ".t2"
      OUTPUT_NAME "${_name}_${TEMPO2_ARCH}_${_type}")
    target_link_libraries(${_target} PRIVATE tempo2_lib sofa ${_deps})
    install(TARGETS ${_target}
      LIBRARY DESTINATION "${TEMPO2_PLUGIN_INSTALL_DIR}")
  endforeach()
endfunction()

tempo2_add_plugin_list(vanilla.plugins)

# Warn if upstream added a new plugin list category that CMake does not know.
set(_known_plugin_lists
  vanilla.plugins pgplot.plugins pgplot_fftw.plugins
  pgplot_cfitsio.plugins cfitsio.plugins gsl.plugins)
file(GLOB _found_plugin_lists RELATIVE "${TEMPO2_PLUGIN_LISTS}"
  "${TEMPO2_PLUGIN_LISTS}/*.plugins")
foreach(_pl IN LISTS _found_plugin_lists)
  if(NOT _pl IN_LIST _known_plugin_lists)
    message(WARNING "tempo2: unknown plugin list '${_pl}'; add it to plugin/CMakeLists.txt")
  endif()
endforeach()

if(PGPLOT_FOUND)
  tempo2_add_plugin_list(pgplot.plugins TEMPO2_PGPLOT)
  if(TEMPO2_FFTW3_FOUND)
    tempo2_add_plugin_list(pgplot_fftw.plugins TEMPO2_PGPLOT TEMPO2_FFTW3)
  endif()
  if(TEMPO2_CFITSIO_FOUND)
    tempo2_add_plugin_list(pgplot_cfitsio.plugins TEMPO2_PGPLOT TEMPO2_CFITSIO)
  endif()
endif()

if(TEMPO2_CFITSIO_FOUND)
  tempo2_add_plugin_list(cfitsio.plugins TEMPO2_CFITSIO)
endif()

if(TEMPO2_GSL_FOUND)
  tempo2_add_plugin_list(gsl.plugins TEMPO2_GSL)
endif()
