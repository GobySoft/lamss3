# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

if(IS_DIRECTORY "${LAMSS_CMAKE_DIR}/../core/src/python/lamss/mission")
  get_filename_component(_lamss_python "${LAMSS_CMAKE_DIR}/../core/src/python" ABSOLUTE)
else()
  set(_lamss_python "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/python3/dist-packages")
endif()
lamss_add_pytest(lamss_mit_mission_mbat_generate ${CMAKE_CURRENT_SOURCE_DIR}/test_mbat_generate.py
  PYTHONPATH ${_lamss_python})
lamss_add_pytest(lamss_mit_mission_mbat_visualize ${CMAKE_CURRENT_SOURCE_DIR}/test_mbat_visualize.py
  PYTHONPATH ${_lamss_python})
lamss_add_pytest(lamss_mit_mission_mbat_check_loiter_waypoints
  ${CMAKE_CURRENT_SOURCE_DIR}/test_check_loiter_waypoints.py)

option(LAMSS_MIT_MBAT_MISSION_TESTS "Run the mbat mission tests that are off in CI" OFF)
option(LAMSS_MIT_MBAT_REALTIME_TEST "Also run the mbat mission test at warp 1 (about 10 minutes)" OFF)

find_program(LAMSS_SUPERVISORD supervisord)
find_program(LAMSS_GOBYD gobyd)
find_program(LAMSS_MOOSDB MOOSDB)
find_program(LAMSS_GOBY_LOG_TOOL goby_log_tool)
if(LAMSS_SUPERVISORD AND LAMSS_GOBYD AND LAMSS_MOOSDB)
  set(_test ${PROJECT_SOURCE_DIR}/missions/cruise/mbat/test/mbat.yml)
  if(LAMSS_MIT_MBAT_MISSION_TESTS)
    lamss_add_mission_test(NAME lamss_mit_mission_mbat_ci CRUISE mbat VARIANT ci TIMEOUT 900 TEST ${_test})
    if(LAMSS_GOBY_LOG_TOOL)
      find_package(Python3 COMPONENTS Interpreter REQUIRED)
      set_tests_properties(lamss_mit_mission_mbat_ci PROPERTIES FIXTURES_SETUP mbat_ci_logs)
      add_test(NAME lamss_mit_mission_mbat_ci_bearing
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_track_bearing.py
          ${PROJECT_SOURCE_DIR}/missions/log/lamss_mit_mission_mbat_ci --tolerance 20
          -l ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/liblamss_core_protobuf.so)
      add_test(NAME lamss_mit_mission_mbat_ci_waypoints
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_loiter_waypoints.py
          ${PROJECT_SOURCE_DIR}/missions/log/lamss_mit_mission_mbat_ci --clockwise
          --center 0 0 --radius 200 --segments 6 --depth 15 --tolerance 2 --count 3
          -l ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/liblamss_core_protobuf.so)
      set_tests_properties(lamss_mit_mission_mbat_ci_bearing lamss_mit_mission_mbat_ci_waypoints
        PROPERTIES FIXTURES_REQUIRED mbat_ci_logs)
    endif()
    lamss_add_mission_test(NAME lamss_mit_mission_mbat_two_auv CRUISE mbat VARIANT two_auv TIMEOUT 900
      TEST ${CMAKE_CURRENT_SOURCE_DIR}/two_auv.yml)
    # uSimPassiveSonar keeps up with a mission only if it has the CPU to itself
    set_tests_properties(lamss_mit_mission_mbat_ci lamss_mit_mission_mbat_two_auv
      PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim)
  endif()
  if(LAMSS_MIT_MBAT_MISSION_TESTS)
    # warp 2, as the ci variant; these check no sonar output, so uSimPassiveSonar's lost frames do not matter
    foreach(_hybrid spermwhale morpheus)
      lamss_add_mission_test(NAME lamss_mit_mission_mbat_${_hybrid} CRUISE mbat VARIANT ${_hybrid} SET warp=2
        TIMEOUT 900 TEST ${CMAKE_CURRENT_SOURCE_DIR}/${_hybrid}.yml)
      set_tests_properties(lamss_mit_mission_mbat_${_hybrid} PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim)
    endforeach()
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    # fetches its two HYCOM files (2.8 MB) from the lamss-virtual-ocean bucket on first run
    lamss_add_mission_test(NAME lamss_mit_mission_mbat_hycom CRUISE mbat VARIANT hycom SET warp=2 TIMEOUT 900
      TEST ${CMAKE_CURRENT_SOURCE_DIR}/hycom.yml)
    set_tests_properties(lamss_mit_mission_mbat_hycom PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim
      FIXTURES_SETUP mbat_hycom_logs)
    add_test(NAME lamss_mit_mission_mbat_hycom_values
      COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_ocean_model.py
        ${PROJECT_SOURCE_DIR}/missions/log/lamss_mit_mission_mbat_hycom)
    set_tests_properties(lamss_mit_mission_mbat_hycom_values PROPERTIES FIXTURES_REQUIRED mbat_hycom_logs)
  endif()
  # the mbat test with BELLHOP ray acoustics; needs iBellhop (netsim-apps) and bellhop.exe (Fortran)
  find_program(LAMSS_IBELLHOP iBellhop)
  if(LAMSS_MIT_MBAT_MISSION_TESTS AND LAMSS_IBELLHOP AND CMAKE_Fortran_COMPILER)
    lamss_add_mission_test(NAME lamss_mit_mission_mbat_bellhop CRUISE mbat VARIANT bellhop SET warp=2
      TIMEOUT 900 TEST ${_test})
    set_tests_properties(lamss_mit_mission_mbat_bellhop PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim)
  endif()
  # acomms through netsim; also needs netsim_udp and netsim_manager (netsim-apps)
  find_program(LAMSS_NETSIM_UDP netsim_udp)
  if(LAMSS_MIT_MBAT_MISSION_TESTS AND LAMSS_IBELLHOP AND LAMSS_NETSIM_UDP AND CMAKE_Fortran_COMPILER)
    lamss_add_mission_test(NAME lamss_mit_mission_mbat_netsim CRUISE mbat VARIANT netsim TIMEOUT 900
      TEST ${CMAKE_CURRENT_SOURCE_DIR}/netsim.yml)
    set_tests_properties(lamss_mit_mission_mbat_netsim PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim)
  endif()
  get_property(_active GLOBAL PROPERTY LAMSS_ACTIVE_TOOLBOXES)
  if("hydroman" IN_LIST _active)
    lamss_add_mission_test(NAME lamss_mit_mission_mbat_hydroman CRUISE mbat VARIANT hydroman TIMEOUT 900
      TEST ${CMAKE_CURRENT_SOURCE_DIR}/hydroman.yml)
    set_tests_properties(lamss_mit_mission_mbat_hydroman PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim)
    if(LAMSS_MIT_MBAT_MISSION_TESTS)
      foreach(_hybrid spermwhale morpheus)
        lamss_add_mission_test(NAME lamss_mit_mission_mbat_${_hybrid}_hydroman CRUISE mbat
          VARIANT ${_hybrid}_hydroman TIMEOUT 900 TEST ${CMAKE_CURRENT_SOURCE_DIR}/${_hybrid}_hydroman.yml)
        set_tests_properties(lamss_mit_mission_mbat_${_hybrid}_hydroman PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim)
      endforeach()
    endif()
  endif()
  if(LAMSS_MIT_MBAT_REALTIME_TEST)
    lamss_add_mission_test(NAME lamss_mit_mission_mbat CRUISE mbat TIMEOUT 1200 TEST ${_test})
    set_tests_properties(lamss_mit_mission_mbat PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim)
  endif()
else()
  message(STATUS "lamss_mit mbat mission tests: not registered, needs supervisord, gobyd and MOOSDB")
endif()
