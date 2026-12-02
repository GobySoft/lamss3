# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(wt REQUIRED)
lamss_find_moos()
lamss_add_library(liaison
  NO_EXPORT
  SOURCES icex_liaison_load.cpp liaison_icex.cpp
  PROTOS liaison_icex_config.proto
  LINK_LIBRARIES
    goby
    goby_zeromq
    goby_moos
    Wt::Wt
    lamss::core_protobuf
    lamss::icex_protobuf)
