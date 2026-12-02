# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

find_program(LAMSS_SUPERVISORD supervisord)
find_program(LAMSS_GOBYD gobyd)
find_program(LAMSS_MOOSDB MOOSDB)
find_program(LAMSS_GOBY_LOG_TOOL goby_log_tool)
if(LAMSS_SUPERVISORD AND LAMSS_GOBYD AND LAMSS_MOOSDB)
  # fetches its bathymetry and EEOF set (0.3 MB) from the lamss-virtual-ocean bucket on first run
  lamss_add_mission_test(NAME lamss_icex_mission_icex20 CRUISE icex20 TIMEOUT 600
    TEST ${PROJECT_SOURCE_DIR}/missions/cruise/icex20/test/icex20.yml)
  set_tests_properties(lamss_icex_mission_icex20 PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim)
  # Macrura navigating with HydroMAN under the ice, corrected by the tracking range
  lamss_add_mission_test(NAME lamss_icex_mission_icex20_hydroman CRUISE icex20 VARIANT hydroman
    TIMEOUT 600 TEST ${PROJECT_SOURCE_DIR}/missions/cruise/icex20/test/icex20.yml)
  set_tests_properties(lamss_icex_mission_icex20_hydroman PROPERTIES
    RESOURCE_LOCK lamss_mit_sonar_sim FIXTURES_SETUP icex20_hydroman_logs)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  add_test(NAME lamss_icex_mission_icex20_hydroman_nav
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_hydroman.py
      ${PROJECT_SOURCE_DIR}/missions/log/lamss_icex_mission_icex20_hydroman --count 3 --tolerance 10)
  set_tests_properties(lamss_icex_mission_icex20_hydroman_nav PROPERTIES FIXTURES_REQUIRED icex20_hydroman_logs)
  if(LAMSS_GOBY_LOG_TOOL)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    # the tracker draws on goby_liaison's map where Goby has map features
    get_target_property(_goby_include_dirs goby INTERFACE_INCLUDE_DIRECTORIES)
    set(_map)
    foreach(_dir IN LISTS _goby_include_dirs)
      if(EXISTS "${_dir}/goby/middleware/protobuf/map.pb.h")
        set(_map --map)
      endif()
    endforeach()
    set_tests_properties(lamss_icex_mission_icex20 PROPERTIES FIXTURES_SETUP icex20_logs)
    add_test(NAME lamss_icex_mission_icex20_tracking
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_tracking.py
        ${PROJECT_SOURCE_DIR}/missions/log/lamss_icex_mission_icex20 --tolerance 10 --count 3 ${_map}
        -l ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/liblamss_core_protobuf.so)
    set_tests_properties(lamss_icex_mission_icex20_tracking PROPERTIES FIXTURES_REQUIRED icex20_logs)
  endif()
endif()
