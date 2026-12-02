# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_app(uSimModemRange MOOS
  SOURCES SimModemRange.cpp
  PROTOS SimModemRange_config.proto
  LINK_LIBRARIES lamss::virtual_ocean_protobuf netsim_acousticstoolbox netsim_messages)
