# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_find_ivp(contacts geometry mbutil)
lamss_add_app(uSimICEXMotion MOOS
  SOURCES uSimICEXMotion.cpp
  PROTOS uSimICEXMotion_config.proto
  LINK_LIBRARIES IvP::contacts IvP::geometry IvP::mbutil)
