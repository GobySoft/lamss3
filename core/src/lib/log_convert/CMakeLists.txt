# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

# liblamss_core_log_convert.so: the converter registry, and core's converters for
# lamss_log_convert_load
lamss_add_library(log_convert
  SOURCES registry.cpp core_converters.cpp map_converters.cpp moos_converters.cpp
  LINK_LIBRARIES goby lamss::core_protobuf lamss::core_map)
target_include_directories(lamss_core_log_convert PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>)

file(GLOB _rule_sets "${CMAKE_CURRENT_SOURCE_DIR}/rules/*.yml")
foreach(_rule_set IN LISTS _rule_sets)
  get_filename_component(_era "${_rule_set}" NAME_WE)
  install(FILES "${_rule_set}" RENAME core.yml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/lamss/log_convert/${_era})
endforeach()
