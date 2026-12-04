# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_find_moos()
add_executable(lamss_icex_moos_probe moos_probe.cpp)
target_link_libraries(lamss_icex_moos_probe PRIVATE MOOS::MOOS)
add_dependencies(lamss_icex_all lamss_icex_moos_probe)

find_program(LAMSS_MOOSDB MOOSDB)
if(LAMSS_MOOSDB)
  add_test(NAME lamss_icex_moos_smoke
    COMMAND ${CMAKE_COMMAND} -E env
      LAMSS_MOOSDB=${LAMSS_MOOSDB}
      LAMSS_MOOS_PROBE=$<TARGET_FILE:lamss_icex_moos_probe>
      LAMSS_USIMICEXMOTION=$<TARGET_FILE:uSimICEXMotion>
      ${CMAKE_CURRENT_SOURCE_DIR}/moos_smoke.sh)
  set_tests_properties(lamss_icex_moos_smoke PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
endif()
