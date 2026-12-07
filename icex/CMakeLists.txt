# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.22...4.2)
project(lamss_icex CXX)
include(${CMAKE_CURRENT_SOURCE_DIR}/../cmake/LamssToolbox.cmake OPTIONAL RESULT_VARIABLE _in_tree)
if(NOT _in_tree)
  find_package(lamss_core REQUIRED)
  include(LamssToolbox)
endif()
lamss_toolbox(NAME icex REQUIRES core autonomy virtual_ocean sonar mit hydroman OPTIONAL gui)

# netsim's package refers to Boost::serialization without finding it.
find_package(Boost REQUIRED COMPONENTS serialization)
find_package(NETSIM CONFIG REQUIRED)
lamss_export_code(
  "find_package(Boost REQUIRED COMPONENTS serialization)"
  "find_package(NETSIM CONFIG REQUIRED)")

add_subdirectory(src/lib/protobuf)
add_subdirectory(src/lib/moos_gateway_plugin)
add_subdirectory(src/lib/trilateration)
add_subdirectory(src/lib/log_convert)
# Wt comes with gui, so that only machines with gui active need a display library
if(LAMSS_HAVE_GUI)
  add_subdirectory(src/lib/liaison)
else()
  message(STATUS "icex: not building the Liaison ICEX tab (the gui toolbox is not active)")
endif()
add_subdirectory(src/bin/lamss_icex_optimizer)
add_subdirectory(src/bin/lamss_icex_tracker)
add_subdirectory(src/bin/pICEXNav)
add_subdirectory(src/bin/uSimICEXMotion)
add_subdirectory(src/python)
if(BUILD_TESTING)
  add_subdirectory(src/test)
endif()

lamss_toolbox_export()
