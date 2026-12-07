# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(Python3 COMPONENTS Interpreter REQUIRED)
if(LAMSS_HAVE_PYTEST)
  add_test(NAME lamss_core_log_convert
    COMMAND ${CMAKE_COMMAND} -E env LAMSS_LOG_CONVERT=$<TARGET_FILE:lamss_log_convert>
      PYTHONDONTWRITEBYTECODE=1
      ${Python3_EXECUTABLE} -m pytest -q -p no:cacheprovider
      ${CMAKE_CURRENT_SOURCE_DIR}/test_log_convert.py)
endif()

lamss_add_test(lamss_core_log_convert_map_converters
  SOURCES map_converters.cpp LINK_LIBRARIES lamss::core_log_convert)
target_compile_definitions(lamss_core_log_convert_map_converters PRIVATE
  LAMSS_CORE_RULES_DIR="${PROJECT_SOURCE_DIR}/src/lib/log_convert/rules")

lamss_add_test(lamss_core_log_convert_alog_input
  SOURCES alog_input.cpp LINK_LIBRARIES lamss::core_log_convert)
target_compile_definitions(lamss_core_log_convert_alog_input PRIVATE
  LAMSS_ALOG_EXCERPT="${CMAKE_CURRENT_SOURCE_DIR}/data/sea_dragon_excerpt.alog"
  LAMSS_TEST_SCRATCH="${CMAKE_CURRENT_BINARY_DIR}")

if(LAMSS_HAVE_PYTEST)
  add_test(NAME lamss_core_log_convert_alog
    COMMAND ${CMAKE_COMMAND} -E env LAMSS_LOG_CONVERT=$<TARGET_FILE:lamss_log_convert>
      PYTHONDONTWRITEBYTECODE=1
      ${Python3_EXECUTABLE} -m pytest -q -p no:cacheprovider
      ${CMAKE_CURRENT_SOURCE_DIR}/test_alog_convert.py)
endif()
