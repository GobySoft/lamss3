# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(Boost REQUIRED COMPONENTS thread filesystem)
lamss_add_library(durip SOURCES durip.cpp
  LINK_LIBRARIES lamss::sonar_protobuf DM7820::DM7820 Boost::thread Boost::filesystem)

install(FILES ${PROJECT_SOURCE_DIR}/cmake/FindDM7820.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/lamss_sonar)
lamss_export_code(
  "list(APPEND CMAKE_MODULE_PATH \"\${CMAKE_CURRENT_LIST_DIR}\")"
  "find_package(DM7820 REQUIRED)"
  "find_package(Boost REQUIRED COMPONENTS thread filesystem)")
