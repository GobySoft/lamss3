// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include <boost/algorithm/string/trim.hpp>

#include "goby/middleware/frontseat/groups.h"
#include "goby/middleware/marshalling/interface.h"

#include "lamss/core/groups.h"
#include "lamss/core/map/node_report.h"

#ifdef LAMSS_HAS_GOBY_MAP
#include "goby/middleware/map/groups.h"

#include "lamss/core/map/feature.h"
#endif

#include "core_converters.h"

namespace
{
using lamss::core::log_convert::Context;
using lamss::core::log_convert::Converter;
using lamss::core::log_convert::Entry;

Entry protobuf_entry(const Entry& in, const goby::middleware::Group& group,
                     const google::protobuf::Message& message)
{
    Entry out;
    out.time = in.time;
    out.scheme = goby::middleware::MarshallingScheme::PROTOBUF;
    out.group = std::string(group);
    out.type = message.GetDescriptor()->full_name();
    out.data = message.SerializeAsString();
    out.node = in.node;
    return out;
}

// pLogger pads alog values with trailing spaces
std::string moos_value(const Entry& in) { return boost::trim_copy(in.data); }

std::vector<Entry> node_report_to_node_status(const Entry& in, const Context& /*ctx*/)
{
    auto report = lamss::core::map::parse_node_report(moos_value(in));
    std::vector<Entry> out{protobuf_entry(in, lamss::core::groups::node_report, report)};
    if (auto status = lamss::core::map::node_status(report))
        out.push_back(protobuf_entry(in, goby::middleware::frontseat::groups::node_status, *status));
    return out;
}

#ifdef LAMSS_HAS_GOBY_MAP
template <typename Convert> Converter feature_converter(Convert convert)
{
    return [convert](const Entry& in, const Context& ctx) -> std::vector<Entry>
    {
        auto feature = convert(moos_value(in));
        if (!feature)
            return {};
        auto layer = ctx.args.find("layer");
        if (layer != ctx.args.end() && feature->active())
            feature->set_layer(layer->second);
        return {protobuf_entry(in, goby::middleware::map::groups::feature, *feature)};
    };
}
#endif
} // namespace

void lamss::core::log_convert::register_map_converters(Registry& registry)
{
    registry.add("node_report_to_node_status", node_report_to_node_status);
#ifdef LAMSS_HAS_GOBY_MAP
    using namespace lamss::core::map;
    registry.add("old_view_point_to_feature", feature_converter(from_old_view_point));
    registry.add("old_view_polygon_to_feature",
                 feature_converter([](const std::string& s)
                                   { return from_old_view_seglist(s, true); }));
    registry.add("old_view_seglist_to_feature",
                 feature_converter([](const std::string& s)
                                   { return from_old_view_seglist(s, false); }));
    registry.add("view_circle_to_feature", feature_converter(from_view_circle));
#endif
}
