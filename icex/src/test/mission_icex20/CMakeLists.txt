# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

if(IS_DIRECTORY "${LAMSS_CMAKE_DIR}/../core/src/python/lamss/mission")
  get_filename_component(_lamss_python "${LAMSS_CMAKE_DIR}/../core/src/python" ABSOLUTE)
else()
  set(_lamss_python "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/python3/dist-packages")
endif()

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
  # Macrura's transmissions moved to its 25 kHz modem, heard by the hydrohole, and back
  lamss_add_mission_test(NAME lamss_icex_mission_icex20_transmit_25khz CRUISE icex20 TIMEOUT 600
    TEST ${CMAKE_CURRENT_SOURCE_DIR}/transmit_25khz.yml)
  set_tests_properties(lamss_icex_mission_icex20_transmit_25khz PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  # the ice drifting fast enough, and the op region re-posted often enough, to see it followed
  lamss_add_mission_test(NAME lamss_icex_mission_icex20_camp CRUISE icex20 TIMEOUT 600
    SET environment.ice.drift_speed=0.5
        platform.macrura.subsystem.main.component.mission_manager.follow_reference.period=30
    TEST ${PROJECT_SOURCE_DIR}/missions/cruise/icex20/test/icex20.yml)
  set_tests_properties(lamss_icex_mission_icex20_camp PROPERTIES
    RESOURCE_LOCK lamss_mit_sonar_sim FIXTURES_SETUP icex20_camp_logs)
  add_test(NAME lamss_icex_mission_icex20_camp_following
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_camp.py
      ${PROJECT_SOURCE_DIR}/missions/log/lamss_icex_mission_icex20_camp
      --op-box=-5000,-5000:-5000,5000:5000,5000:5000,-5000 --abort-offset 50,50
      --count 2 --tolerance 3 --min-shift 10 --ice-draft 2.5,3.5)
  set_tests_properties(lamss_icex_mission_icex20_camp_following PROPERTIES
    FIXTURES_REQUIRED icex20_camp_logs)
  add_test(NAME lamss_icex_mission_icex20_hydroman_nav
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_hydroman.py
      ${PROJECT_SOURCE_DIR}/missions/log/lamss_icex_mission_icex20_hydroman --count 3 --tolerance 10)
  set_tests_properties(lamss_icex_mission_icex20_hydroman_nav PROPERTIES FIXTURES_REQUIRED icex20_hydroman_logs)
  # M3's acceptance, with and without the tracking range's corrections reaching HydroMAN; the ice
  # drifts fast enough for the uncorrected error to show within the run. HydroMAN takes about a
  # seventh of each fix, so a 0.1 m/s velocity error settles near 18 m: hence the 25 m bound.
  lamss_add_mission_test(NAME lamss_icex_mission_icex20_acceptance CRUISE icex20 VARIANT hydroman
    TIMEOUT 900 SET environment.ice.drift_speed=0.1
    TEST ${CMAKE_CURRENT_SOURCE_DIR}/acceptance.yml)
  lamss_add_mission_test(NAME lamss_icex_mission_icex20_acceptance_uncorrected CRUISE icex20 VARIANT hydroman
    TIMEOUT 900 SET environment.ice.drift_speed=0.1 platform.macrura.subsystem.main.component.icex_nav.hydroman=false
    TEST ${CMAKE_CURRENT_SOURCE_DIR}/acceptance.yml)
  set_tests_properties(lamss_icex_mission_icex20_acceptance lamss_icex_mission_icex20_acceptance_uncorrected
    PROPERTIES RESOURCE_LOCK lamss_mit_sonar_sim FIXTURES_SETUP icex20_acceptance_logs)
  add_test(NAME lamss_icex_mission_icex20_acceptance_nav
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_acceptance.py
      --corrected ${PROJECT_SOURCE_DIR}/missions/log/lamss_icex_mission_icex20_acceptance
      --uncorrected ${PROJECT_SOURCE_DIR}/missions/log/lamss_icex_mission_icex20_acceptance_uncorrected
      --bound 25 --growth 30)
  set_tests_properties(lamss_icex_mission_icex20_acceptance_nav PROPERTIES FIXTURES_REQUIRED icex20_acceptance_logs)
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
    # the same run played back: every message each node recorded is published to it again
    lamss_add_replay_test(NAME lamss_icex_mission_icex20_replay CRUISE icex20
      FROM lamss_icex_mission_icex20 TIMEOUT 300)
    set_tests_properties(lamss_icex_mission_icex20_replay PROPERTIES FIXTURES_REQUIRED icex20_logs)
    # and what sea_dragon's Liaison draws from it; the delay lets the test subscribe first
    lamss_add_replay_test(NAME lamss_icex_mission_icex20_replay_display CRUISE icex20
      FROM lamss_icex_mission_icex20 TEST ${CMAKE_CURRENT_SOURCE_DIR}/replay_display.yml TIMEOUT 420
      SET platform.sea_dragon.subsystem.main.component.replay.start_delay=15)
    set_tests_properties(lamss_icex_mission_icex20_replay_display PROPERTIES FIXTURES_REQUIRED icex20_logs)
    # today's tracker and optimizer run again on that recording, and the tracker's fixes are the
    # recorded ones; this needs a goby_playback with group_map (Goby 3.9)
    find_program(LAMSS_GOBY_PLAYBACK goby_playback)
    set(_playback_config)
    if(LAMSS_GOBY_PLAYBACK)
      execute_process(COMMAND ${LAMSS_GOBY_PLAYBACK} --example_config
        OUTPUT_VARIABLE _playback_config ERROR_QUIET TIMEOUT 30)
    endif()
    if(_playback_config MATCHES "group_map")
      lamss_add_replay_test(NAME lamss_icex_mission_icex20_rerun CRUISE icex20
        FROM lamss_icex_mission_icex20 TIMEOUT 300 RERUN tracker,optimizer)
      set_tests_properties(lamss_icex_mission_icex20_rerun PROPERTIES
        FIXTURES_REQUIRED icex20_logs FIXTURES_SETUP icex20_rerun_logs)
      add_test(NAME lamss_icex_mission_icex20_rerun_tracking
        COMMAND ${CMAKE_COMMAND} -E env
          PYTHONPATH=${PROJECT_SOURCE_DIR}/src/python:${PROJECT_SOURCE_DIR}/../core/src/python
          PYTHONDONTWRITEBYTECODE=1
          ${Python3_EXECUTABLE} -m lamss_icex.compare_tracking
          ${PROJECT_SOURCE_DIR}/missions/log/lamss_icex_mission_icex20_rerun
          --min-pairs 2 --max-median 1 --max-unpaired 0.34
          -l ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/liblamss_core_protobuf.so
          -l ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}/liblamss_icex_protobuf.so)
      set_tests_properties(lamss_icex_mission_icex20_rerun_tracking PROPERTIES
        FIXTURES_REQUIRED icex20_rerun_logs)
    else()
      message(STATUS "lamss_icex_mission_icex20_rerun: not registered, goby_playback has no group_map")
    endif()
  endif()
endif()

if(LAMSS_SUPERVISORD AND LAMSS_GOBYD AND LAMSS_MOOSDB AND LAMSS_GOBY_LOG_TOOL)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  # a short log of core's example cruise stands in for each converted log of a paper session
  add_test(NAME lamss_icex_mission_icex20_recording_replay
    COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=${_lamss_python} PYTHONDONTWRITEBYTECODE=1
      LAMSS_ROOT=${LAMSS_ROOT} LAMSS_PREFIX=${CMAKE_INSTALL_PREFIX}
      ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/replay_recording.py
      --instance lamss_icex_mission_icex20_recording_replay)
  set_tests_properties(lamss_icex_mission_icex20_recording_replay PROPERTIES TIMEOUT 300)
endif()

lamss_add_pytest(lamss_icex_mission_icex20_recordings ${CMAKE_CURRENT_SOURCE_DIR}/test_icex20_recordings.py
  PYTHONPATH ${_lamss_python})
lamss_add_pytest(lamss_icex_mission_icex20_rerun_config ${CMAKE_CURRENT_SOURCE_DIR}/test_icex20_rerun.py
  PYTHONPATH ${_lamss_python})
