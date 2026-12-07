// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "log_convert.h"

namespace lamss::core::log_convert
{
// node_report_to_node_status, old_view_point_to_feature, old_view_polygon_to_feature,
// old_view_seglist_to_feature, view_circle_to_feature
void register_map_converters(Registry& registry);

void register_moos_converters(Registry& registry);
} // namespace lamss::core::log_convert
