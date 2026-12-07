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
