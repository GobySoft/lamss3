# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_proto(protobuf
  PROTOS
    lamss/icex/icex_tracking.proto
    lamss/icex/optimizer_data.proto
  LINK_LIBRARIES lamss::core_protobuf netsim_messages)
install(FILES lamss/icex/groups.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/lamss/icex)
