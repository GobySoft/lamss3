# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_test(lamss_icex_trilateration_test SOURCES trilateration.cpp
  LINK_LIBRARIES lamss::icex_trilateration)
