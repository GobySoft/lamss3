// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lamss/core/map/feature.h"

#include <cmath>
#include <cstdlib>
#include <map>
#include <vector>

#include <boost/algorithm/string.hpp>
#include <google/protobuf/text_format.h>

namespace
{
using lamss::core::map::Feature;
using Point = goby::middleware::protobuf::map::Point;

const std::string waypoint_colour{"#ff2ec2"};
const std::string helm_colour{"#1c9fcb"};
const std::string circle_colour{"#007fff"};

std::optional<double> to_number(const std::string& s)
{
    const std::string t = boost::trim_copy(s);
    if (t.empty())
        return std::nullopt;
    char* end = nullptr;
    double value = std::strtod(t.c_str(), &end);
    if (end != t.c_str() + t.size() || !std::isfinite(value))
        return std::nullopt;
    return value;
}

bool to_bool(const std::string& s, bool fallback)
{
    const std::string t = boost::to_lower_copy(boost::trim_copy(s));
    if (t == "true" || t == "1")
        return true;
    if (t == "false" || t == "0")
        return false;
    return fallback;
}

struct OldView
{
    std::map<std::string, std::string> values;
    std::vector<std::pair<double, double>> vertices;
};

// tokens separated by ':', each "key,value" or "x,y"
OldView parse_old_view(const std::string& value)
{
    OldView out;
    std::vector<std::string> tokens;
    boost::split(tokens, value, boost::is_any_of(":"));
    for (const auto& token : tokens)
    {
        auto comma = token.find(',');
        if (comma == std::string::npos)
            continue;
        std::string first = token.substr(0, comma), second = token.substr(comma + 1);
        auto x = to_number(first), y = to_number(second);
        if (x && y)
            out.vertices.emplace_back(*x, *y);
        else if (!x)
            out.values[boost::trim_copy(first)] = boost::trim_copy(second);
    }
    return out;
}

void set_xy(Point* point, const std::pair<double, double>& xy)
{
    point->set_x(xy.first);
    point->set_y(xy.second);
}

// false when the view is inactive and the feature only erases its id
bool start_feature(Feature& feature, const std::map<std::string, std::string>& values,
                   const std::string& layer, double duration)
{
    auto label = values.find("label");
    if (label == values.end() || label->second.empty())
        return false;
    feature.set_id(label->second);
    auto active = values.find("active");
    feature.set_active(active == values.end() || to_bool(active->second, true));
    if (!feature.active())
        return true;
    feature.set_layer(layer);
    feature.set_duration(duration);
    auto entity = lamss::core::map::label_entity(label->second);
    if (!entity.empty())
        feature.set_entity(entity);
    return true;
}
} // namespace

std::string lamss::core::map::label_entity(const std::string& label)
{
    auto underscore = label.find('_');
    return underscore == std::string::npos ? std::string() : label.substr(0, underscore);
}

std::optional<Feature> lamss::core::map::from_old_view_point(const std::string& value)
{
    auto view = parse_old_view(value);
    Feature feature;
    if (!start_feature(feature, view.values, "Waypoints", view_point_duration))
        return std::nullopt;
    if (!feature.active())
        return feature;
    if (view.vertices.empty())
        return std::nullopt;

    const auto& xy = view.vertices.back();
    feature.mutable_style()->set_stroke(waypoint_colour);

    auto& point = *feature.add_part();
    set_xy(point.mutable_point(), xy);
    point.mutable_style()->set_fill(waypoint_colour);
    point.mutable_style()->set_vertex_size(5);
    auto type = view.values.find("type");
    std::string what =
        type == view.values.end() ? std::string("point") : boost::to_lower_copy(type->second);
    point.set_label(feature.has_entity() ? feature.entity() + " " + what : feature.id());

    if (feature.has_entity())
    {
        auto& line = *feature.add_part();
        line.mutable_path()->add_point()->set_relative_to(feature.entity());
        set_xy(line.mutable_path()->add_point(), xy);
        line.mutable_style()->set_dashed(true);
        line.mutable_style()->set_stroke_width(1);
    }
    return feature;
}

std::optional<Feature> lamss::core::map::from_old_view_seglist(const std::string& value,
                                                               bool closed)
{
    auto view = parse_old_view(value);
    Feature feature;
    if (!start_feature(feature, view.values, "Helm", view_seglist_duration))
        return std::nullopt;
    if (!feature.active())
        return feature;

    // pViewMessage closes polygons by repeating the first vertex
    if (closed && view.vertices.size() > 1 && view.vertices.front() == view.vertices.back())
        view.vertices.pop_back();
    if (view.vertices.size() < 2)
        return std::nullopt;

    feature.mutable_style()->set_stroke(helm_colour);
    feature.mutable_style()->set_stroke_width(1);
    auto& path = *feature.add_part()->mutable_path();
    path.set_closed(closed);
    for (const auto& xy : view.vertices) set_xy(path.add_point(), xy);
    return feature;
}

std::optional<Feature> lamss::core::map::from_view_circle(const std::string& value)
{
    std::map<std::string, std::string> values;
    std::vector<std::string> pairs;
    boost::split(pairs, value, boost::is_any_of(","));
    for (const auto& pair : pairs)
    {
        auto equals = pair.find('=');
        if (equals != std::string::npos)
            values[boost::to_lower_copy(boost::trim_copy(pair.substr(0, equals)))] =
                boost::trim_copy(pair.substr(equals + 1));
    }
    if (!values.count("label"))
        values["label"] = "view_circle";

    Feature feature;
    if (!start_feature(feature, values, "Helm", view_seglist_duration))
        return std::nullopt;
    if (!feature.active())
        return feature;

    auto x = to_number(values["x"]), y = to_number(values["y"]),
         radius = to_number(values["radius"]);
    if (!x || !y || !radius || *radius <= 0)
        return std::nullopt;

    feature.mutable_style()->set_stroke(circle_colour);
    feature.mutable_style()->set_stroke_width(1);
    auto& circle = *feature.add_part()->mutable_circle();
    circle.mutable_center()->set_x(*x);
    circle.mutable_center()->set_y(*y);
    circle.set_radius(*radius);
    return feature;
}

std::optional<Feature> lamss::core::map::from_text(const std::string& value)
{
    std::string text = boost::trim_copy(value);
    const std::string prefix = "@PB[";
    if (boost::starts_with(text, prefix))
    {
        auto close = text.find(']');
        if (close == std::string::npos ||
            text.substr(prefix.size(), close - prefix.size()) != Feature::descriptor()->full_name())
            return std::nullopt;
        text = text.substr(close + 1);
    }
    Feature feature;
    google::protobuf::TextFormat::Parser parser;
    parser.AllowPartialMessage(false);
    if (!parser.ParseFromString(text, &feature))
        return std::nullopt;
    return feature;
}
