# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

add_subdirectory(protobuf)
add_subdirectory(moos_smoke)
add_subdirectory(moos_gateway_plugin)
if(TARGET lamss_icex_liaison)
  add_subdirectory(liaison)
endif()
add_subdirectory(trilateration)
add_subdirectory(log_convert)
add_subdirectory(transmit_swap)
add_subdirectory(python)
add_subdirectory(mission_icex20)
