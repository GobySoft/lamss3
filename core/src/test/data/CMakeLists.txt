# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_pytest(lamss_core_data ${CMAKE_CURRENT_SOURCE_DIR}/test_data.py
  PYTHONPATH ${PROJECT_SOURCE_DIR}/src/python)
lamss_add_pytest(lamss_core_data_fetch ${CMAKE_CURRENT_SOURCE_DIR}/test_fetch.py
  PYTHONPATH ${PROJECT_SOURCE_DIR}/src/python)
lamss_add_pytest(lamss_core_data_convert ${CMAKE_CURRENT_SOURCE_DIR}/test_convert.py
  PYTHONPATH ${PROJECT_SOURCE_DIR}/src/python)
