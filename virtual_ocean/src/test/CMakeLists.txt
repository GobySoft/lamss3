# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

add_subdirectory(protobuf)
add_subdirectory(moos_smoke)
if(NETSIM_FOUND)
  add_subdirectory(moos_gateway_plugin)
endif()
