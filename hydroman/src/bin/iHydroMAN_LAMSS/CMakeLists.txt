# Copyright 2021-2026 Massachusetts Institute of Technology
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_find_ivp(contacts geometry mbutil)
lamss_add_app(iHydroMAN_LAMSS MOOS
  SOURCES HydroMAN_LAMSS.cpp HydroMAN_LAMSS_Info.cpp main.cpp
  LINK_LIBRARIES
    lamss::hydroman_protobuf
    lamss::autonomy_protobuf
    lamss_hydroman_upstream_hydroman_tcp
    lamss_hydroman_upstream_hydroman_protobuf
    goby_frontseat_bluefin
    IvP::contacts
    IvP::geometry
    IvP::mbutil)
