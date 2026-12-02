# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_find_goby_zeromq()
lamss_add_app(lamss_icex_tracker MOOS
  SOURCES icex_tracker.cpp
  PROTOS config.proto
  LINK_LIBRARIES
    goby_zeromq
    lamss::icex_protobuf
    lamss::icex_trilateration
    lamss::virtual_ocean_protobuf)

# goby3 3.7.0+18 (3.0 branch from f0a744e0) draws goby.middleware.protobuf.map.Feature in goby_liaison
get_target_property(_goby_include_dirs goby INTERFACE_INCLUDE_DIRECTORIES)
foreach(_dir IN LISTS _goby_include_dirs)
  if(EXISTS "${_dir}/goby/middleware/protobuf/map.pb.h")
    target_compile_definitions(lamss_icex_tracker PRIVATE LAMSS_ICEX_HAS_GOBY_MAP)
    message(STATUS "lamss_icex_tracker: drawing on goby_liaison's map")
  endif()
endforeach()
