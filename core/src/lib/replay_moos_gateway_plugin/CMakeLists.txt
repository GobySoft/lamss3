# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_find_moos()

lamss_add_library(replay_moos_gateway_plugin
  NO_EXPORT
  SOURCES replay_moos_gateway_plugin.cpp
  LINK_LIBRARIES
    goby
    goby_zeromq
    goby_moos
    lamss::core_protobuf
    lamss::core_moos_translator)
set_target_properties(lamss_core_replay_moos_gateway_plugin PROPERTIES
  OUTPUT_NAME lamss_replay_moos_gateway_plugin)
