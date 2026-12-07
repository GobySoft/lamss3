# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_pytest(lamss_icex_python ${CMAKE_CURRENT_SOURCE_DIR}
  PYTHONPATH ${PROJECT_SOURCE_DIR}/src/python ${PROJECT_SOURCE_DIR}/../core/src/python)
