# Helpers for reading simple variable assignments from the upstream
# automake Makefile.am files, so the CMake build follows upstream source
# list changes automatically.
#
# Supported syntax:
#   VAR = value
#   VAR += value
#   backslash line continuations
#   $(VAR) references and $(VAR:OLD=NEW) suffix substitution references

function(tempo2_makefile_var makefile var out)
  file(STRINGS "${makefile}" _lines)
  set(_buf "")
  foreach(_line IN LISTS _lines)
    if(_line MATCHES "\\\\$")
      string(REGEX REPLACE "\\\\$" "" _line "${_line}")
      string(APPEND _buf "${_line} ")
    else()
      set(_cur "${_buf}${_line}")
      set(_buf "")
      if(_cur MATCHES "^[ \t]*([A-Za-z0-9_]+)[ \t]*(\\+?=)[ \t]*(.*)$")
        set(_name "${CMAKE_MATCH_1}")
        set(_op "${CMAKE_MATCH_2}")
        set(_val "${CMAKE_MATCH_3}")
        if(_op STREQUAL "+=")
          string(APPEND _vars_${_name} " ${_val}")
        else()
          set(_vars_${_name} "${_val}")
        endif()
      endif()
    endif()
  endforeach()

  set(_vn "_vars_${var}")
  if(NOT DEFINED ${_vn})
    set(${out} "" PARENT_SCOPE)
    return()
  endif()

  set(_val "${${_vn}}")
  set(_iter 0)
  while(_val MATCHES "\\$\\(([^)]+)\\)" AND _iter LESS 50)
    math(EXPR _iter "${_iter}+1")
    set(_ref "${CMAKE_MATCH_1}")
    if(_ref MATCHES "^([^:]+):([^=]*)=(.*)$")
      set(_rvar "${CMAKE_MATCH_1}")
      set(_from "${CMAKE_MATCH_2}")
      set(_to "${CMAKE_MATCH_3}")
      set(_rvn "_vars_${_rvar}")
      set(_rval "${${_rvn}}")
      string(REPLACE "${_from}" "${_to}" _rval "${_rval}")
    else()
      set(_rvn "_vars_${_ref}")
      set(_rval "${${_rvn}}")
    endif()
    string(REPLACE "\$(${_ref})" "${_rval}" _val "${_val}")
  endwhile()

  set(${out} "${_val}" PARENT_SCOPE)
endfunction()

# Split a Makefile variable value and keep only source files.
function(tempo2_filter_sources str out)
  separate_arguments(_words UNIX_COMMAND "${str}")
  set(_srcs "")
  foreach(_w IN LISTS _words)
    if(_w MATCHES "\\.(c|C|for|f|f90)$")
      list(APPEND _srcs "${_w}")
    endif()
  endforeach()
  set(${out} "${_srcs}" PARENT_SCOPE)
endfunction()
