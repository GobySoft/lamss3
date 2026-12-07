# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

set(LAMSS_ICEX_LOG_CONVERT_LINK
  goby
  goby_moos
  lamss::core_protobuf
  lamss::autonomy_protobuf
  lamss::sonar_protobuf
  lamss::virtual_ocean_protobuf
  lamss::icex_protobuf)
if(TARGET lamss::core_log_convert)
  list(APPEND LAMSS_ICEX_LOG_CONVERT_LINK lamss::core_log_convert)
endif()
set(LAMSS_ICEX_LOG_CONVERT_LINK ${LAMSS_ICEX_LOG_CONVERT_LINK} PARENT_SCOPE)

lamss_add_library(log_convert
  NO_EXPORT
  SOURCES icex_converters.cpp plugin.cpp
  LINK_LIBRARIES ${LAMSS_ICEX_LOG_CONVERT_LINK})
target_include_directories(lamss_icex_log_convert PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
  $<BUILD_INTERFACE:${LAMSS_CMAKE_DIR}/../core/src/lib/log_convert>)

install(FILES rules/2019-2020-hybrid.yml
  DESTINATION ${CMAKE_INSTALL_DATADIR}/lamss/log_convert/2019-2020-hybrid
  RENAME icex.yml)
