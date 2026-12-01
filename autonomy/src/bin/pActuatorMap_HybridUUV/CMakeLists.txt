# Copyright 2022-2026 Massachusetts Institute of Technology
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_find_ivp(apputil mbutil)
lamss_add_app(pActuatorMap_HybridUUV MOOS
  SOURCES ActuatorMap_Glider.cpp ActuatorMap_Glider_Info.cpp main.cpp
  LINK_LIBRARIES lamss::autonomy_protobuf IvP::apputil IvP::mbutil)
