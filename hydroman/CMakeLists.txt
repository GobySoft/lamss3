# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.22...4.2)
project(lamss_hydroman CXX)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/LamssToolbox.cmake OPTIONAL RESULT_VARIABLE _in_tree)
if(NOT _in_tree)
  find_package(lamss_core REQUIRED)
  include(LamssToolbox)
endif()
lamss_toolbox(NAME hydroman REQUIRES core autonomy)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/LamssHydroMAN.cmake)

add_subdirectory(src/lib/protobuf)
add_subdirectory(src/bin/iHydroMAN_LAMSS)

lamss_toolbox_export()
