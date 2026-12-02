# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

# The gateway plugins' MOOS side, for toolboxes that add a plugin of their own
lamss_find_moos()
lamss_add_library(moos_translator HEADER_ONLY LINK_LIBRARIES goby goby_zeromq goby_moos)
