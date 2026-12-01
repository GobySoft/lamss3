# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_app(iDurip MOOS
  SOURCES iDurip.cpp iDuripMain.cpp
  PROTOS iDurip_config.proto
  LINK_LIBRARIES lamss::sonar_protobuf lamss::sonar_durip lamss::sonar_durip_util)
