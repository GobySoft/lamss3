# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_test(lamss_icex_transmit_swap_test SOURCES transmit_swap.cpp
  LINK_LIBRARIES lamss::icex_protobuf)
target_include_directories(lamss_icex_transmit_swap_test PRIVATE ${PROJECT_SOURCE_DIR}/src/bin/pICEXNav)
