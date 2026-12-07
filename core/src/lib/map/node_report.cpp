// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lamss/core/map/node_report.h"

#include <cmath>

#include <boost/algorithm/string/case_conv.hpp>

#include "goby/moos/moos_protobuf_helpers.h"
#include "goby/moos/moos_string.h"

namespace
{
// Not a goby::moos::MOOSTranslator: each one fills a process-wide algorithm table without a lock,
// as goby's coroner gateway plugin does on its own thread
using KeyValuePairs = goby::moos::MOOSTranslation<
    goby::moos::protobuf::TranslatorEntry::TECHNIQUE_COMMA_SEPARATED_KEY_EQUALS_VALUE_PAIRS>;
} // namespace

lamss::core::LegacyNodeReport lamss::core::map::parse_node_report(const std::string& value)
{
    LegacyNodeReport report;
    KeyValuePairs::parse(value, &report);

    if (report.has_time() && !report.has_utc_time())
        report.set_utc_time(report.time());
    else if (report.has_utc_time() && !report.has_time())
        report.set_time(report.utc_time());
    double depth;
    if (!report.has_depth() && goby::moos::val_from_string(depth, value, "DEP"))
        report.set_depth(depth);
    return report;
}

std::string lamss::core::map::serialize_node_report(const LegacyNodeReport& report)
{
    std::string serialized;
    KeyValuePairs::serialize(&serialized, report);
    return serialized;
}

std::optional<lamss::core::map::NodeStatus>
lamss::core::map::node_status(const LegacyNodeReport& report)
{
    if (!report.has_lat() || !report.has_lon() || !std::isfinite(report.lat()) ||
        !std::isfinite(report.lon()))
        return std::nullopt;

    NodeStatus status;
    status.set_time(report.time());
    status.set_name(report.name());
    std::string type = boost::algorithm::to_upper_copy(report.type());
    goby::middleware::frontseat::protobuf::VehicleType vehicle_type;
    if (goby::middleware::frontseat::protobuf::VehicleType_Parse(type, &vehicle_type))
        status.set_type(vehicle_type);
    status.mutable_global_fix()->set_lat(report.lat());
    status.mutable_global_fix()->set_lon(report.lon());
    if (report.has_depth())
        status.mutable_global_fix()->set_depth(report.depth());
    if (report.has_x() && report.has_y())
    {
        status.mutable_local_fix()->set_x(report.x());
        status.mutable_local_fix()->set_y(report.y());
        if (report.has_depth())
            status.mutable_local_fix()->set_z(-report.depth());
    }
    status.mutable_pose()->set_heading(report.hdg());
    status.mutable_speed()->set_over_ground(report.spd());
    return status;
}
