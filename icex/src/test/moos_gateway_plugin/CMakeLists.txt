# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

# runs the installed lamss_goby_moos_gateway, so after `lamss build` or an install
find_program(LAMSS_MOOSDB MOOSDB)
find_program(LAMSS_GOBYD gobyd)
find_program(LAMSS_GOBY goby)
if(LAMSS_MOOSDB AND LAMSS_GOBYD AND LAMSS_GOBY)
  add_test(NAME lamss_icex_moos_gateway_plugin
    COMMAND ${CMAKE_COMMAND} -E env
      LAMSS_MOOSDB=${LAMSS_MOOSDB}
      LAMSS_GOBYD=${LAMSS_GOBYD}
      LAMSS_GOBY=${LAMSS_GOBY}
      LAMSS_GOBY_MOOS_GATEWAY=${CMAKE_INSTALL_FULL_BINDIR}/lamss_goby_moos_gateway
      LAMSS_GATEWAY_PLUGINS=$<TARGET_FILE_NAME:lamss_icex_moos_gateway_plugin>
      LAMSS_TEST_LIBRARIES=$<TARGET_FILE:lamss_icex_protobuf>
      LAMSS_MOOS_PROBE=$<TARGET_FILE:lamss_icex_moos_probe>
      GATEWAY_TEST=${CMAKE_CURRENT_SOURCE_DIR}/gateway.yml
      ${CMAKE_CURRENT_SOURCE_DIR}/gateway.sh ?ICEX_HYDROPHONE_RX_DEPTH_H1~90 ?ICEX_HYDROPHONE_RX_DEPTH_H2~90)
  set_tests_properties(lamss_icex_moos_gateway_plugin PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
endif()
