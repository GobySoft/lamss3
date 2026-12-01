# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_app(uSimADCP_OceanModel MOOS
  SOURCES uSimADCP_OceanModel.cpp
  PROTOS uSimADCP_OceanModel_config.proto
  LINK_LIBRARIES netsim_acousticstoolbox lamss::virtual_ocean_henrik_util lamss::core_henrik_util lamss::virtual_ocean_protobuf)
