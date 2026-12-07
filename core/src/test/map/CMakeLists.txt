# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

if(LAMSS_HAS_GOBY_MAP)
  lamss_add_test(lamss_core_map_feature SOURCES feature.cpp LINK_LIBRARIES lamss::core_map)
endif()
