# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

# What goby_liaison's map draws, from LAMSS MOOS variables: for the gateway plugin and the log
# converter alike
lamss_find_moos()

# goby3 3.8.0 (3.0 branch from f0a744e0) draws goby.middleware.protobuf.map.Feature in goby_liaison
get_target_property(_goby_include_dirs goby INTERFACE_INCLUDE_DIRECTORIES)
set(LAMSS_HAS_GOBY_MAP OFF)
foreach(_dir IN LISTS _goby_include_dirs)
  if(EXISTS "${_dir}/goby/middleware/protobuf/map.pb.h")
    set(LAMSS_HAS_GOBY_MAP ON)
  endif()
endforeach()
message(STATUS "lamss_core map features (goby map.proto): ${LAMSS_HAS_GOBY_MAP}")
set(LAMSS_HAS_GOBY_MAP ${LAMSS_HAS_GOBY_MAP} PARENT_SCOPE)

set(_sources node_report.cpp)
if(LAMSS_HAS_GOBY_MAP)
  list(APPEND _sources feature.cpp)
endif()
lamss_add_library(map SOURCES ${_sources}
  LINK_LIBRARIES goby goby_moos lamss::core_protobuf)
if(LAMSS_HAS_GOBY_MAP)
  target_compile_definitions(lamss_core_map PUBLIC LAMSS_HAS_GOBY_MAP)
endif()
