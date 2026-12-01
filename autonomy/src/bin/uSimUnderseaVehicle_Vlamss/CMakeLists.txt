# Copyright 2022-2026 Massachusetts Institute of Technology
# SPDX-License-Identifier: GPL-3.0-or-later

find_path(LAMSS_NEWMAT_INCLUDE_DIR newmat/newmatap.h REQUIRED)
find_library(LAMSS_NEWMAT_LIBRARY newmat REQUIRED)
find_package(Threads REQUIRED)
lamss_find_ivp(apputil mbutil)
lamss_add_app(uSimUnderseaVehicle_Vlamss MOOS
  SOURCES SimUnderseaVehicle.cpp SimUnderseaVehicle_Info.cpp main.cpp
  LINK_LIBRARIES
    lamss::autonomy_protobuf
    lamss::core_supun_util
    IvP::apputil
    IvP::mbutil
    ${LAMSS_NEWMAT_LIBRARY}
    Threads::Threads)
target_include_directories(uSimUnderseaVehicle_Vlamss SYSTEM PRIVATE ${LAMSS_NEWMAT_INCLUDE_DIR})
