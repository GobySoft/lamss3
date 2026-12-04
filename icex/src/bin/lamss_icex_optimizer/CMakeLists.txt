# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_find_goby_zeromq()
lamss_add_app(lamss_icex_optimizer
  SOURCES icex_optimizer.cpp
  PROTOS config.proto
  LINK_LIBRARIES goby_zeromq lamss::icex_protobuf lamss::virtual_ocean_protobuf netsim_messages)
