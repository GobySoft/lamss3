// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LAMSS_CORE_MOOS_GATEWAY_PLUGIN_MAP_FEATURE_H
#define LAMSS_CORE_MOOS_GATEWAY_PLUGIN_MAP_FEATURE_H

#include <optional>
#include <string>

#include "goby/middleware/protobuf/map.pb.h"

namespace lamss
{
namespace core
{
namespace map
{
using Feature = goby::middleware::protobuf::map::Feature;

constexpr double view_point_duration{3600};
constexpr double view_seglist_duration{8 * 3600};

// "<vehicle>_..." -> "<vehicle>"; empty when the label has no '_'
std::string label_entity(const std::string& label);

// pViewMessage's OLD_VIEW_POINT: active,<bool>:label,<veh>_<TYPE>:type,<TYPE>:source,...:<x>,<y>
std::optional<Feature> from_old_view_point(const std::string& value);

// pViewMessage's OLD_VIEW_POLYGON (closed) or OLD_VIEW_SEGLIST:
// active,<bool>:label,<veh>_<MISSION>-<POLYTYPE>:edge_size,0:vertex_size,0:<x>,<y>:...
std::optional<Feature> from_old_view_seglist(const std::string& value, bool closed);

// MOOS-IvP XYCircle spec: x=<x>,y=<y>,radius=<r>,label=<label>[,active=<bool>]...
std::optional<Feature> from_view_circle(const std::string& value);

// "@PB[goby.middleware.protobuf.map.Feature] <text format>" or text format alone
std::optional<Feature> from_text(const std::string& value);

} // namespace map
} // namespace core
} // namespace lamss

#endif
