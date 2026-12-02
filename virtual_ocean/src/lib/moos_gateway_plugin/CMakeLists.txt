# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_find_moos()
lamss_add_library(moos_gateway_plugin
  NO_EXPORT
  SOURCES moos_gateway_plugin.cpp
  LINK_LIBRARIES
    goby
    goby_zeromq
    goby_moos
    lamss::core_moos_translator
    lamss::virtual_ocean_protobuf
    netsim_messages)
