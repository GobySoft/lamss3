# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(yaml-cpp REQUIRED)
if(TARGET yaml-cpp::yaml-cpp)
  set(_yaml yaml-cpp::yaml-cpp)
else()
  set(_yaml yaml-cpp)
endif()

# the converters without the plugin entry point, whose Registry lives in the converter
lamss_add_test(lamss_icex_log_convert_test
  SOURCES log_convert.cpp ${PROJECT_SOURCE_DIR}/src/lib/log_convert/icex_converters.cpp
  LINK_LIBRARIES ${LAMSS_ICEX_LOG_CONVERT_LINK} ${_yaml})
target_include_directories(lamss_icex_log_convert_test PRIVATE
  ${PROJECT_SOURCE_DIR}/src/lib/log_convert
  ${LAMSS_CMAKE_DIR}/../core/src/lib/log_convert)
target_compile_definitions(lamss_icex_log_convert_test PRIVATE
  LAMSS_ICEX20_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}"
  LAMSS_ICEX_RULES="${PROJECT_SOURCE_DIR}/src/lib/log_convert/rules/2019-2020-hybrid.yml")
