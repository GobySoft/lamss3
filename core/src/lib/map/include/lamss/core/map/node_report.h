// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LAMSS_CORE_MAP_NODE_REPORT_H
#define LAMSS_CORE_MAP_NODE_REPORT_H

#include <optional>
#include <string>

#include "goby/middleware/protobuf/frontseat_data.pb.h"

#include "lamss/core/node_status.pb.h"

namespace lamss
{
namespace core
{
namespace map
{
using NodeStatus = goby::middleware::frontseat::protobuf::NodeStatus;

// NODE_REPORT's "NAME=...,TYPE=...,UTC_TIME=...,X=...,Y=...,LAT=...,LON=...": time and utc_time
// are each filled from the other, and pNodeReporter's DEP is read as depth
LegacyNodeReport parse_node_report(const std::string& value);

std::string serialize_node_report(const LegacyNodeReport& report);

// For Goby clients of node positions, such as goby_liaison's map; nullopt unless lat and lon are
// finite
std::optional<NodeStatus> node_status(const LegacyNodeReport& report);

} // namespace map
} // namespace core
} // namespace lamss

#endif
