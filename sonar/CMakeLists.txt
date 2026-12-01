# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.22...4.2)
project(lamss_sonar C CXX)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/LamssToolbox.cmake OPTIONAL RESULT_VARIABLE _in_tree)
if(NOT _in_tree)
  find_package(lamss_core REQUIRED)
  include(LamssToolbox)
endif()
lamss_toolbox(NAME sonar REQUIRES core autonomy)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# The DURIP array's driver needs RTD's DM7820 library, which only a vehicle with the board has.
find_package(DM7820 QUIET)
option(LAMSS_SONAR_DURIP "Build lib_durip's DM7820 driver and iDurip" ${DM7820_FOUND})
if(LAMSS_SONAR_DURIP AND NOT DM7820_FOUND)
  message(FATAL_ERROR "LAMSS_SONAR_DURIP is ON but RTD's DM7820 library was not found: set DM7820_ROOT")
endif()
if(LAMSS_SONAR_DURIP)
  message(STATUS "sonar: DM7820 library found: building lib_durip's driver and iDurip")
else()
  message(STATUS "sonar: DM7820 library not found: not building lib_durip's driver or iDurip")
endif()

add_subdirectory(src/lib/protobuf)
add_subdirectory(src/lib/henrik_util)
add_subdirectory(src/lib/track)
add_subdirectory(src/lib/durip_util)
if(LAMSS_SONAR_DURIP)
  add_subdirectory(src/lib/durip)
  add_subdirectory(src/bin/iDurip)
endif()
add_subdirectory(src/bin/pGeoTracker)
add_subdirectory(src/bin/pLamssAEL)
add_subdirectory(src/bin/pLamssBearingTracker)
add_subdirectory(src/bin/pLamssCBF)
add_subdirectory(src/bin/pLamssTrackManager)
if(BUILD_TESTING)
  add_subdirectory(src/test)
endif()

lamss_toolbox_export()
