# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.22...4.2)
project(lamss_hydroman CXX)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/LamssToolbox.cmake OPTIONAL RESULT_VARIABLE _in_tree)
if(NOT _in_tree)
  find_package(lamss_core REQUIRED)
  include(LamssToolbox)
endif()
# mit: the hydroman variant extends its mbat cruise and Bluefin 21 platforms
lamss_toolbox(NAME hydroman REQUIRES core autonomy virtual_ocean sonar mit)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/LamssHydroMAN.cmake)

lamss_toolbox_export()
