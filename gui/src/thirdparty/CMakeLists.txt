# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(pybind11 CONFIG QUIET)
find_package(Python3 COMPONENTS Interpreter Development.Module QUIET)
if(pybind11_FOUND AND Python3_Development.Module_FOUND)
  set(_pymoos_default ON)
else()
  set(_pymoos_default OFF)
endif()
option(LAMSS_GUI_PYMOOS "Build pymoos, the Python MOOS client of the Display Center" ${_pymoos_default})

if(LAMSS_GUI_PYMOOS)
  set(Python_EXECUTABLE ${Python3_EXECUTABLE})
  add_subdirectory(python-moos)
  install(TARGETS pymoos LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/python3/dist-packages)
  add_dependencies(lamss_gui_all pymoos)
else()
  message(STATUS "pymoos: not built (needs pybind11-dev and python3-dev); the Display Center cannot run")
endif()
