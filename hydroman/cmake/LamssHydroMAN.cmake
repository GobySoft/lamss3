# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

# HydroMAN is private, so it is fetched only when this toolbox is built; lamss3 builds and runs
# without it.
set(LAMSS_HYDROMAN_REPOSITORY "https://github.com/GobySoft/hydroman.git" CACHE STRING
  "HydroMAN git repository (a URL, or the path of a local clone)")
set(LAMSS_HYDROMAN_COMMIT "ad303df4dd00e5cd666198b4e10a1188b1d852b3" CACHE STRING
  "HydroMAN commit to build")

include(ExternalProject)
include(GNUInstallDirs)

set(_hm_src "${CMAKE_CURRENT_BINARY_DIR}/upstream")
set(_hm_libs hydroman_tcp HydroMAN_MOOSGeodesy)
set(_hm_byproducts "${_hm_src}/lib/libhydroman_protobuf.a")
foreach(_lib IN LISTS _hm_libs)
  list(APPEND _hm_byproducts "${_hm_src}/lib/lib${_lib}.so")
endforeach()

# HydroMAN writes its binaries and libraries into its own source tree (bin/, lib/), so it is built
# from a clone of its own under this build directory
ExternalProject_Add(hydroman_upstream
  GIT_REPOSITORY "${LAMSS_HYDROMAN_REPOSITORY}"
  GIT_TAG "${LAMSS_HYDROMAN_COMMIT}"
  GIT_PROGRESS OFF
  UPDATE_DISCONNECTED ON
  SOURCE_DIR "${_hm_src}"
  BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/upstream-build"
  CMAKE_ARGS
    -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
    -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
    -Duse_moosivp_package=ON
    -DCMAKE_BUILD_RPATH_USE_ORIGIN=ON
    "-DCMAKE_BUILD_RPATH=\$ORIGIN/../${CMAKE_INSTALL_LIBDIR}"
  INSTALL_COMMAND ""
  BUILD_BYPRODUCTS ${_hm_byproducts})

# imported targets need their include directories to exist before the clone
file(MAKE_DIRECTORY "${_hm_src}/include/lib_hydroman_protobuf")

foreach(_lib IN LISTS _hm_libs)
  add_library(lamss_hydroman_upstream_${_lib} SHARED IMPORTED GLOBAL)
  set_target_properties(lamss_hydroman_upstream_${_lib} PROPERTIES
    IMPORTED_LOCATION "${_hm_src}/lib/lib${_lib}.so"
    INTERFACE_INCLUDE_DIRECTORIES "${_hm_src}/include")
  add_dependencies(lamss_hydroman_upstream_${_lib} hydroman_upstream)
endforeach()
add_library(lamss_hydroman_upstream_hydroman_protobuf STATIC IMPORTED GLOBAL)
set_target_properties(lamss_hydroman_upstream_hydroman_protobuf PROPERTIES
  IMPORTED_LOCATION "${_hm_src}/lib/libhydroman_protobuf.a"
  INTERFACE_INCLUDE_DIRECTORIES "${_hm_src}/include;${_hm_src}/include/lib_hydroman_protobuf")
add_dependencies(lamss_hydroman_upstream_hydroman_protobuf hydroman_upstream)

install(DIRECTORY "${_hm_src}/bin/" DESTINATION ${CMAKE_INSTALL_BINDIR} USE_SOURCE_PERMISSIONS)
install(DIRECTORY "${_hm_src}/lib/" DESTINATION ${CMAKE_INSTALL_LIBDIR}
  FILES_MATCHING PATTERN "*.so*")
