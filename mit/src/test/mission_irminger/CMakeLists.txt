# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

if(IS_DIRECTORY "${LAMSS_CMAKE_DIR}/../core/src/python/lamss/mission")
  get_filename_component(_lamss_python "${LAMSS_CMAKE_DIR}/../core/src/python" ABSOLUTE)
else()
  set(_lamss_python "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/python3/dist-packages")
endif()
lamss_add_pytest(lamss_mit_mission_irminger_generate ${CMAKE_CURRENT_SOURCE_DIR}/test_irminger_generate.py
  PYTHONPATH ${_lamss_python})

# LAMSS_MIT_MBAT_MISSION_TESTS (mission_mbat) also gates this one: the same platforms and run time
if(LAMSS_MIT_MBAT_MISSION_TESTS AND LAMSS_SUPERVISORD AND LAMSS_GOBYD AND LAMSS_MOOSDB)
  # fetches its bathymetry (0.7 MB) from the lamss-virtual-ocean bucket on first run
  # warp 2, as mbat's ci variant; the test checks no sonar output
  lamss_add_mission_test(NAME lamss_mit_mission_irminger CRUISE irminger SET warp=2 TIMEOUT 900
    TEST ${PROJECT_SOURCE_DIR}/missions/cruise/irminger/test/irminger.yml)
  set_tests_properties(lamss_mit_mission_irminger PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim)
endif()
