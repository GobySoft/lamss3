# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_proto(protobuf
  PROTOS
    lamss/virtual_ocean/adcp_profile.proto
    lamss/virtual_ocean/modem_sim.proto
    lamss/virtual_ocean/pinger.proto
    lamss/virtual_ocean/targetsim.proto)
install(FILES lamss/virtual_ocean/groups.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/lamss/virtual_ocean)
target_include_directories(lamss_virtual_ocean_protobuf PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>)
