# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_app(pICEXNav MOOS
  SOURCES ICEXNav.cpp
  PROTOS config.proto
  LINK_LIBRARIES lamss::icex_protobuf lamss::autonomy_protobuf lamss::hydroman_protobuf)
