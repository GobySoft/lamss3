# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

find_program(LAMSS_MOOSDB MOOSDB)
find_program(LAMSS_GOBYD gobyd)
find_program(LAMSS_GOBY goby)
find_program(LAMSS_GOBY_MOOS_GATEWAY goby_moos_gateway)
if(LAMSS_MOOSDB AND LAMSS_GOBYD AND LAMSS_GOBY AND LAMSS_GOBY_MOOS_GATEWAY)
  add_test(NAME lamss_core_replay_moos_gateway_plugin
    COMMAND ${CMAKE_COMMAND} -E env
      LAMSS_MOOSDB=${LAMSS_MOOSDB}
      LAMSS_GOBYD=${LAMSS_GOBYD}
      LAMSS_GOBY=${LAMSS_GOBY}
      LAMSS_GOBY_MOOS_GATEWAY=${LAMSS_GOBY_MOOS_GATEWAY}
      LAMSS_GATEWAY_PLUGIN=$<TARGET_FILE:lamss_core_moos_gateway_plugin>
      LAMSS_REPLAY_GATEWAY_PLUGIN=$<TARGET_FILE:lamss_core_replay_moos_gateway_plugin>
      LAMSS_CORE_PROTOBUF=$<TARGET_FILE:lamss_core_protobuf>
      LAMSS_MOOS_PROBE=$<TARGET_FILE:lamss_core_moos_probe>
      LAMSS_REPLAY_TEST=${CMAKE_CURRENT_SOURCE_DIR}/replay_gateway.yml
      ${CMAKE_CURRENT_SOURCE_DIR}/replay_gateway.sh)
  set_tests_properties(lamss_core_replay_moos_gateway_plugin PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
endif()
