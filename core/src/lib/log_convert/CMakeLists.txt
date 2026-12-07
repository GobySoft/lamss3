# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(yaml-cpp REQUIRED)
if(TARGET yaml-cpp::yaml-cpp)
  set(_yaml yaml-cpp::yaml-cpp)
else()
  set(_yaml yaml-cpp)
endif()

lamss_add_library(log_convert
  SOURCES
    alog_input.cpp
    convert.cpp
    core_plugin.cpp
    descriptor_check.cpp
    goby_input.cpp
    goby_log.cpp
    input.cpp
    map_converters.cpp
    moos_converters.cpp
    plugins.cpp
    registry.cpp
    rules.cpp
  LINK_LIBRARIES goby lamss::core_protobuf lamss::core_map ${_yaml} ${CMAKE_DL_LIBS})
target_include_directories(lamss_core_log_convert PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/lamss/core/log_convert>)
# today's core types must be in the generated pool even though no code here names them
target_link_options(lamss_core_log_convert PRIVATE "LINKER:--no-as-needed")

install(FILES log_convert.h input.h core_converters.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/lamss/core/log_convert)

file(GLOB _eras RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/rules" "${CMAKE_CURRENT_SOURCE_DIR}/rules/*.yml")
foreach(_era_file IN LISTS _eras)
  string(REGEX REPLACE "\\.yml$" "" _era "${_era_file}")
  install(FILES "rules/${_era_file}" DESTINATION ${CMAKE_INSTALL_DATADIR}/lamss/log_convert/${_era}
    RENAME core.yml)
endforeach()
