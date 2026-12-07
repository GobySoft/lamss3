// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

// Checks core's map converters, found by name through lamss_log_convert_load, on values recorded
// in the ICEX 2020 alogs (trailing spaces as pLogger wrote them). Each must publish what the live
// gateway plugin would for the same MOOS variable:
// - node_report_to_node_status: the LegacyNodeReport on lamss::moos::NODE_REPORT and, with a
//   finite LAT and LON, a NodeStatus on goby::middleware::frontseat::node_status; reports from
//   pEchoVar, pAcommsHandler, the 2020 gateway (lower-case keys) and pLamssMissionManager (DEP and
//   TIME rather than DEPTH and UTC_TIME);
// - old_view_point_to_feature, old_view_polygon_to_feature, view_circle_to_feature: Features on
//   goby::middleware::map::feature, including pAcommsHandler's polygons padded with nan vertices,
//   the tracker's error ellipse, an empty polygon and an erased circle (no output, or an inactive
//   feature);
// - old_view_seglist_to_feature: no 2020 log has OLD_VIEW_SEGLIST, so the op box drawn open;
// - a `layer` argument replaces the layer of active features only;
// - core's 2019-2020-hybrid rules send each of these variables, by the client that posted it, to
//   its converter or drop it (the 2020 gateway's copies of view_geometry, the .goby's duplicate
//   NODE_REPORTs), and every converter they name is registered.

#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>

#include <unistd.h>

#include "goby/middleware/marshalling/interface.h"
#include "goby/middleware/protobuf/frontseat_data.pb.h"

#include "lamss/core/node_status.pb.h"

#ifdef LAMSS_HAS_GOBY_MAP
#include "goby/middleware/protobuf/map.pb.h"
#endif

#include "core_converters.h"
#include "rules.h"

#define CHECK(condition)                                                              \
    do {                                                                              \
        if (!(condition))                                                             \
        {                                                                             \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #condition \
                      << std::endl;                                                   \
            return 1;                                                                 \
        }                                                                             \
    } while (false)

using namespace lamss::core::log_convert;
using NodeStatus = goby::middleware::frontseat::protobuf::NodeStatus;

namespace
{
Registry registry_;

Entry moos(const std::string& variable, const std::string& value)
{
    Entry entry;
    entry.time = goby::time::SystemClock::time_point(std::chrono::seconds(1583967798));
    entry.scheme = MOOS_SCHEME;
    entry.type = variable;
    entry.data = value;
    entry.node = "sea_dragon";
    return entry;
}

std::vector<Entry> convert(const std::string& converter, const Entry& in,
                           std::map<std::string, std::string> args = {})
{
    Context ctx;
    ctx.session.id = "20200311T230306";
    ctx.args = std::move(args);
    const Converter* c = registry_.find(converter);
    if (!c)
    {
        std::cerr << "no converter " << converter << std::endl;
        std::exit(1);
    }
    return (*c)(in, ctx);
}

bool is_protobuf(const Entry& out, const Entry& in, const std::string& group,
                 const std::string& type)
{
    return out.scheme == goby::middleware::MarshallingScheme::PROTOBUF && out.group == group &&
           out.type == type && out.time == in.time && out.node == in.node;
}

const std::string node_report_group{"lamss::moos::NODE_REPORT"};
const std::string node_status_group{"goby::middleware::frontseat::node_status"};

int node_report()
{
    {
        auto in = moos("NODE_REPORT",
                       "NAME=sea_dragon,TYPE=ship,MOOSDB_TIME=-1,UTC_TIME=1583967798,X=1."
                       "0074640235398,Y=2.02199221495539,LAT=71.1773483333333,LON=-142."
                       "404103333333,SPD=1.42621500082148e-09,HDG=26.4849262891497,DEPTH=0 ");
        auto out = convert("node_report_to_node_status", in);
        CHECK(out.size() == 2);
        CHECK(is_protobuf(out[0], in, node_report_group, "lamss.core.LegacyNodeReport"));
        lamss::core::LegacyNodeReport report;
        CHECK(report.ParseFromString(out[0].data));
        CHECK(report.name() == "sea_dragon" && report.type() == "ship");
        CHECK(report.utc_time() == 1583967798 && report.time() == 1583967798);
        CHECK(report.depth() == 0 && report.moosdb_time() == -1);

        CHECK(is_protobuf(out[1], in, node_status_group,
                          "goby.middleware.frontseat.protobuf.NodeStatus"));
        NodeStatus status;
        CHECK(status.ParseFromString(out[1].data));
        CHECK(status.name() == "sea_dragon");
        CHECK(status.type() == goby::middleware::frontseat::protobuf::SHIP);
        CHECK(status.time() == 1583967798);
        CHECK(status.global_fix().lat() == 71.1773483333333);
        CHECK(status.global_fix().lon() == -142.404103333333);
        CHECK(status.global_fix().depth() == 0);
        CHECK(status.local_fix().x() == 1.0074640235398);
        CHECK(status.local_fix().y() == 2.02199221495539);
        CHECK(status.local_fix().z() == 0);
        CHECK(status.pose().heading() == 26.4849262891497);
        CHECK(status.speed().over_ground() == 1.42621500082148e-09);
    }
    {
        auto in = moos("NODE_REPORT",
                       "NAME=macrura,TYPE=auv,UTC_TIME=1583970506.000000000000000,X=-58,Y=-111,"
                       "LAT=71.176323000231,LON=-142.4056686097,DEPTH=49.9 ");
        auto out = convert("node_report_to_node_status", in);
        CHECK(out.size() == 2);
        NodeStatus status;
        CHECK(status.ParseFromString(out[1].data));
        CHECK(status.type() == goby::middleware::frontseat::protobuf::AUV);
        CHECK(status.time() == 1583970506);
        CHECK(status.global_fix().depth() == 49.9 && status.local_fix().z() == -49.9);
        CHECK(status.local_fix().x() == -58 && status.local_fix().y() == -111);
    }
    {
        // the 2020 gateway's echo of lamss::moos::NODE_REPORT::out; icehole is no VehicleType
        auto in = moos("NODE_REPORT",
                       "name=hydrohole,type=icehole,utc_time=1583967798,x=1.0074640235398,y=2."
                       "02199221495539,lat=71.1773483333333,lon=-142.404103333333,spd=1."
                       "42621500082148e-09,hdg=26.4849262891497,depth=20,time=1583967798");
        auto out = convert("node_report_to_node_status", in);
        CHECK(out.size() == 2);
        NodeStatus status;
        CHECK(status.ParseFromString(out[1].data));
        CHECK(status.name() == "hydrohole" && !status.has_type());
        CHECK(status.global_fix().depth() == 20);
    }
    {
        auto in = moos("NODE_REPORT", "NAME=h1,X=1412,Y=-364,SPD=0,HDG=0,DEP=30,LAT=71.17435682,"
                                      "LON=-142.36470188,TYPE=buoy,YAW=1.5707963,TIME=1583953815 ");
        auto out = convert("node_report_to_node_status", in);
        CHECK(out.size() == 2);
        lamss::core::LegacyNodeReport report;
        CHECK(report.ParseFromString(out[0].data));
        CHECK(report.depth() == 30);
        CHECK(report.time() == 1583953815 && report.utc_time() == 1583953815);
        NodeStatus status;
        CHECK(status.ParseFromString(out[1].data));
        CHECK(status.type() == goby::middleware::frontseat::protobuf::BUOY);
        CHECK(status.time() == 1583953815 && status.global_fix().depth() == 30);
    }
    {
        // without a position the report is still published, but no NodeStatus
        auto out = convert("node_report_to_node_status",
                           moos("NODE_REPORT", "NAME=h1,X=1412,Y=-364,DEP=30,TYPE=buoy,"
                                               "TIME=1583953815"));
        CHECK(out.size() == 1 && out[0].group == node_report_group);
        out = convert("node_report_to_node_status",
                      moos("NODE_REPORT", "NAME=h1,LAT=nan,LON=nan,TIME=1583953815"));
        CHECK(out.size() == 1);
    }
    return 0;
}

#ifdef LAMSS_HAS_GOBY_MAP
using Feature = goby::middleware::protobuf::map::Feature;
const std::string feature_group{"goby::middleware::map::feature"};
const std::string feature_type{"goby.middleware.protobuf.map.Feature"};

int one_feature(const std::vector<Entry>& out, const Entry& in, Feature& feature)
{
    CHECK(out.size() == 1);
    CHECK(is_protobuf(out[0], in, feature_group, feature_type));
    CHECK(feature.ParseFromString(out[0].data));
    return 0;
}

int view_point()
{
    auto in =
        moos("OLD_VIEW_POINT",
             "active,true:label,macrura_WAYPOINT:type,WAYPOINT:source,macrura_WAYPOINT:-200,0 ");
    Feature f;
    CHECK(one_feature(convert("old_view_point_to_feature", in), in, f) == 0);
    CHECK(f.id() == "macrura_WAYPOINT" && f.active() && f.entity() == "macrura");
    CHECK(f.layer() == "Waypoints" && f.duration() == 3600);
    CHECK(f.part_size() == 2 && f.part(0).point().x() == -200 && f.part(0).point().y() == 0);
    CHECK(f.part(0).label() == "macrura waypoint");
    CHECK(f.part(1).path().point(0).relative_to() == "macrura");

    CHECK(one_feature(convert("old_view_point_to_feature", in, {{"layer", "Recorded"}}), in, f) ==
          0);
    CHECK(f.layer() == "Recorded");
    return 0;
}

int view_polygon()
{
    // pAcommsHandler's op box, padded with nan vertices and closed by repeating the first
    auto in = moos("OLD_VIEW_POLYGON",
                   "active,true:label,macrura_DEPLOY-OPBOX:edge_size,0:vertex_size,0:-5000,-5000:-"
                   "5000,5000:5000,5000:5000,-5000:nan,nan:nan,nan:nan,nan:nan,nan:nan,nan:-5000,-"
                   "5000 ");
    Feature f;
    CHECK(one_feature(convert("old_view_polygon_to_feature", in), in, f) == 0);
    CHECK(f.id() == "macrura_DEPLOY-OPBOX" && f.entity() == "macrura" && f.layer() == "Helm");
    CHECK(f.duration() == 8 * 3600);
    CHECK(f.part_size() == 1 && f.part(0).path().closed());
    CHECK(f.part(0).path().point_size() == 4);
    CHECK(f.part(0).path().point(3).x() == 5000 && f.part(0).path().point(3).y() == -5000);

    // the open form of the same op box
    auto open = moos("OLD_VIEW_SEGLIST", in.data);
    CHECK(one_feature(convert("old_view_seglist_to_feature", open), open, f) == 0);
    CHECK(!f.part(0).path().closed() && f.part(0).path().point_size() == 5);

    // the tracker's error ellipse, posted by the 2020 gateway
    auto ellipse = moos(
        "OLD_VIEW_POLYGON",
        "active,true:label,veh4_track_5bcn_error:edge_size,0:vertex_size,0:25.755,-22.8421:25.6814,"
        "-21.4384:25.4615,-20.0501:25.0977,-18.6923:24.594,-17.38:23.9558,-16.1276:23.1902,-14."
        "9487:22.3056,-13.8563:21.3117,-12.8624:20.2193,-11.9778:19.0404,-11.2122:17.788,-10.5741:"
        "16.4757,-10.0703:15.118,-9.70652:13.7296,-9.48663:12.3259,-9.41306:10.9222,-9.48663:9."
        "53386,-9.70652:8.17611,-10.0703:6.86383,-10.5741:5.61139,-11.2122:4.43252,-11.9778:3."
        "34013,-12.8624:2.34619,-13.8563:1.46159,-14.9487:0.696023,-16.1276:0.0578741,-17.38:-0."
        "445863,-18.6923:-0.809671,-20.0501:-1.02956,-21.4384:-1.10313,-22.8421:-1.02956,-24.2458:"
        "-0.809671,-25.6342:-0.445863,-26.9919:0.0578741,-28.3042:0.696023,-29.5566:1.46159,-30."
        "7355:2.34619,-31.8279:3.34013,-32.8218:4.43252,-33.7064:5.61139,-34.472:6.86383,-35.1101:"
        "8.17611,-35.6139:9.53386,-35.9777:10.9222,-36.1976:12.3259,-36.2711:13.7296,-36.1976:15."
        "118,-35.9777:16.4757,-35.6139:17.788,-35.1101:19.0404,-34.472:20.2193,-33.7064:21.3117,-"
        "32.8218:22.3056,-31.8279:23.1902,-30.7355:23.9558,-29.5566:24.594,-28.3042:25.0977,-26."
        "9919:25.4615,-25.6342:25.6814,-24.2458:25.755,-22.8421 ");
    CHECK(one_feature(convert("old_view_polygon_to_feature", ellipse), ellipse, f) == 0);
    CHECK(f.id() == "veh4_track_5bcn_error" && f.entity() == "veh4");
    CHECK(f.part(0).path().closed() && f.part(0).path().point_size() == 60);

    // an ellipse with no points yet, and one of only nan points: nothing to draw
    CHECK(convert("old_view_polygon_to_feature",
                  moos("OLD_VIEW_POLYGON",
                       "active,true:label,veh4_track_4bcn_error:edge_size,0:vertex_size,0 "))
              .empty());
    CHECK(convert("old_view_polygon_to_feature",
                  moos("OLD_VIEW_POLYGON", "active,true:label,veh4_track_1bcn_error:edge_size,0:"
                                           "vertex_size,0:nan,nan:nan,nan:nan,nan"))
              .empty());
    return 0;
}

int view_circle()
{
    auto in = moos("VIEW_CIRCLE", "x=1412.38,y=-364.47,radius=1441.23,duration=0,label=h1_veh4 ");
    Feature f;
    CHECK(one_feature(convert("view_circle_to_feature", in), in, f) == 0);
    CHECK(f.id() == "h1_veh4" && f.active() && f.entity() == "h1" && f.layer() == "Helm");
    CHECK(f.part_size() == 1 && f.part(0).has_circle());
    CHECK(f.part(0).circle().center().x() == 1412.38);
    CHECK(f.part(0).circle().center().y() == -364.47);
    CHECK(f.part(0).circle().radius() == 1441.23);

    auto erase = moos("VIEW_CIRCLE", "x=0,y=0,radius=0,duration=0,active=false,label=h4_veh4 ");
    CHECK(one_feature(convert("view_circle_to_feature", erase, {{"layer", "Recorded"}}), erase,
                      f) == 0);
    CHECK(f.id() == "h4_veh4" && !f.active() && f.part_size() == 0 && !f.has_layer());
    return 0;
}
#endif
int rules()
{
    namespace fs = std::filesystem;
    const std::string era{"2019-2020-hybrid"};
    const fs::path dir =
        fs::temp_directory_path() / ("lamss_map_rules_" + std::to_string(getpid()));
    fs::create_directories(dir / era);
    fs::copy_file(fs::path(LAMSS_CORE_RULES_DIR) / (era + ".yml"), dir / era / "core.yml",
                  fs::copy_options::overwrite_existing);
    auto set = RuleSet::load(era, {dir.string()});
    fs::remove_all(dir);
    set.resolve(registry_);

    auto outcome = [&](int scheme, const std::string& type, const std::string& group)
    {
        Entry entry;
        entry.scheme = scheme;
        entry.type = type;
        entry.group = group;
        auto o = set.apply(entry);
        if (o.action != Rule::Action::convert)
            return std::string(o.action == Rule::Action::drop ? "drop" : "keep");
        return o.rule->converter_name;
    };
    const std::string gateway{"goby::moos::Translator::140504058545920"};
    CHECK(outcome(MOOS_SCHEME, "NODE_REPORT", "pEchoVar") == "node_report_to_node_status");
    CHECK(outcome(MOOS_SCHEME, "NODE_REPORT", gateway) == "node_report_to_node_status");
    CHECK(outcome(MOOS_SCHEME, "NODE_REPORT", "pLamssMissionManager") ==
          "node_report_to_node_status");
    CHECK(outcome(MOOS_SCHEME, "VIEW_CIRCLE", gateway) == "drop");
    CHECK(outcome(MOOS_SCHEME, "VIEW_CIRCLE", "lamss::moos_gateway_plugin::1405") == "drop");
    CHECK(outcome(MOOS_SCHEME, "VIEW_CIRCLE", "pHelmIvP") == "view_circle_to_feature");
    CHECK(outcome(MOOS_SCHEME, "OLD_VIEW_POLYGON", gateway) == "drop");
    CHECK(outcome(MOOS_SCHEME, "OLD_VIEW_POLYGON", "pAcommsHandler") ==
          "old_view_polygon_to_feature");
    CHECK(outcome(MOOS_SCHEME, "OLD_VIEW_POINT", "pAcommsHandler") == "old_view_point_to_feature");
    CHECK(outcome(MOOS_SCHEME, "OLD_VIEW_SEGLIST", "pAcommsHandler") ==
          "old_view_seglist_to_feature");
    CHECK(outcome(MOOS_SCHEME, "VIEW_SEGLIST", gateway) == "drop");
    CHECK(outcome(goby::middleware::MarshallingScheme::PROTOBUF, "lamss.protobuf.LegacyNodeReport",
                  "lamss::moos::NODE_REPORT") == "drop");
    CHECK(outcome(goby::middleware::MarshallingScheme::PROTOBUF, "lamss.protobuf.ViewCircle",
                  "lamss::moos::view_geometry") == "keep");
    return 0;
}
} // namespace

int main()
{
    lamss_log_convert_load(registry_);
    if (node_report())
        return 1;
#ifdef LAMSS_HAS_GOBY_MAP
    if (view_point() || view_polygon() || view_circle() || rules())
        return 1;
#else
    CHECK(!registry_.find("view_circle_to_feature"));
#endif
    std::cout << "all tests passed" << std::endl;
    return 0;
}
