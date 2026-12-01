# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_app(uSimCTD_OceanModel MOOS
  SOURCES uSimCTD_OceanModel.cpp
  PROTOS uSimCTD_OceanModel_config.proto
  LINK_LIBRARIES netsim_acousticstoolbox lamss::virtual_ocean_henrik_util lamss::core_henrik_util)
# GCC 13 false positive copying the one-element depth vector into get_gdem_profile
target_compile_options(uSimCTD_OceanModel PRIVATE -Wno-array-bounds -Wno-stringop-overflow)
