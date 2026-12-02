// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cmath>

#include <boost/algorithm/string/case_conv.hpp>

#include <ivp/XYCircle.h>
#include <ivp/XYSegList.h>

#include "goby/middleware/frontseat/groups.h"
#include "goby/middleware/marshalling/cstr.h"
#include "goby/middleware/marshalling/protobuf.h"
#include "goby/middleware/protobuf/frontseat_data.pb.h"

#include "goby/moos/middleware/moos_plugin_translator.h"
#include "goby/moos/moos_string.h"
#include "goby/moos/moos_translator.h"
#include "goby/moos/protobuf/pAcommsHandler_config.pb.h"

#include "goby/zeromq/application/multi_thread.h"

#include "lamss/core/groups.h"
#include "lamss/core/node_status.pb.h"
#include "lamss/core/status.pb.h"
#include "lamss/core/tagged_acomms.pb.h"
#include "lamss/core/view_circle.pb.h"
#include "lamss/core/view_seglist.pb.h"

#include "moos_gateway_plugin_config.pb.h"

#ifdef LAMSS_HAS_GOBY_MAP
#include "goby/middleware/map/groups.h"

#include "map_feature.h"
#endif

using goby::glog;
using namespace goby::util::logger;

// ensure that liblamss_core_protobuf is linked in
lamss::core::LAMSS_STATUS unused;

class pAcommsHandlerMultiplexTranslation : public goby::moos::Translator
{
  public:
    pAcommsHandlerMultiplexTranslation(const goby::apps::moos::protobuf::GobyMOOSGatewayConfig& cfg)
        : goby::moos::Translator(cfg)
    {
        this->goby()
            .interprocess()
            .subscribe_type_regex<lamss::core::groups::pAcommsHandler_multiplex,
                                  google::protobuf::Message>(
                [&](std::shared_ptr<const google::protobuf::Message> msg,
                    const std::string& /*type*/)
                {
                    glog.is_debug2() && glog << "To MOOS: " << msg->ShortDebugString() << std::endl;

                    std::string serialized;
                    bool is_binary = serialize_for_moos(&serialized, *msg);
                    CMOOSMsg moos_msg = goby::moos::MOOSTranslator::make_moos_msg(
                        cfg.GetExtension(lamss::core::goby_gateway_config).multiplex_moos_var(),
                        serialized, is_binary, goby::moos::moos_technique,
                        msg->GetDescriptor()->full_name());
                    moos().comms().Post(moos_msg);
                });

        this->moos().add_trigger(
            "ACOMMS_ACK_ORIGINAL",
            [&](const CMOOSMsg& msg)
            {
                auto pb_msg = dynamic_parse_for_moos(msg.GetString());
                if (!pb_msg)
                {
                    goby::glog.is_warn() &&
                        goby::glog << "Failed to parse message: " << msg.GetString() << std::endl;
                    return;
                }
                this->goby().interprocess().publish<lamss::core::groups::acomms_ack_original>(
                    pb_msg);
            });

        this->moos().add_trigger(
            "ACOMMS_EXPIRE",
            [&](const CMOOSMsg& msg)
            {
                auto pb_msg = dynamic_parse_for_moos(msg.GetString());
                if (!pb_msg)
                {
                    goby::glog.is_warn() &&
                        goby::glog << "Failed to parse message: " << msg.GetString() << std::endl;
                    return;
                }
                this->goby().interprocess().publish<lamss::core::groups::acomms_expire>(pb_msg);
            });

        this->moos().add_trigger(
            "ACOMMS_MAC_SLOT_START",
            [&](const CMOOSMsg& msg)
            {
                auto pb_msg = dynamic_parse_for_moos(msg.GetString());
                if (!pb_msg)
                {
                    goby::glog.is_warn() &&
                        goby::glog << "Failed to parse message: " << msg.GetString() << std::endl;
                    return;
                }
                this->goby().interprocess().publish<lamss::core::groups::acomms_mac_slot_start>(
                    pb_msg);
            });

        this->moos().add_trigger(
            "HYDROMAN_HEALTH_IN",
            [&](const CMOOSMsg& msg)
            {
                auto pb_msg = dynamic_parse_for_moos(msg.GetString());
                if (!pb_msg)
                {
                    goby::glog.is_warn() &&
                        goby::glog << "Failed to parse message: " << msg.GetString() << std::endl;
                    return;
                }
                this->goby().interprocess().publish<lamss::core::groups::hydroman_health>(pb_msg);
            });

        this->goby()
            .interprocess()
            .subscribe<lamss::core::groups::acomms_raw_in, lamss::core::NamedModemRaw>(
                [this](const lamss::core::NamedModemRaw& message)
                {
                    // post GPS for iSerialNMEA
                    // $GPRMC
                    //    |
                    // 0123
                    const std::string::size_type talker_start_pos = 3;
                    const std::string::size_type talker_size = 3;
                    if (message.msg().raw().size() > (talker_start_pos + talker_size) &&
                        (message.msg().raw().substr(talker_start_pos, talker_size) == "RMC" ||
                         message.msg().raw().substr(talker_start_pos, talker_size) == "GGA"))
                    {
                        this->moos().comms().Notify(
                            boost::to_upper_copy(message.name()) + "_GPS_IN", message.msg().raw());
                    }
                });
    }
};

class NavStatusTranslation : public goby::moos::Translator
{
  public:
    NavStatusTranslation(const goby::apps::moos::protobuf::GobyMOOSGatewayConfig& cfg)
        : goby::moos::Translator(cfg)
    {
        this->moos().add_trigger(
            "LAMSS_STATUS_IN",
            [&](const CMOOSMsg& msg)
            {
                auto pb_msg = dynamic_parse_for_moos(msg.GetString());
                if (!pb_msg)
                {
                    goby::glog.is_warn() &&
                        goby::glog << "Failed to parse message: " << msg.GetString() << std::endl;
                    return;
                }
                this->goby().interprocess().publish<lamss::core::groups::lamss_status_in>(pb_msg);
            });
    }
};

class NodeReportTranslation : public goby::moos::Translator
{
  public:
    NodeReportTranslation(const goby::apps::moos::protobuf::GobyMOOSGatewayConfig& cfg)
        : goby::moos::Translator(cfg)
    {
        {
            goby::moos::protobuf::TranslatorEntry entry;
            entry.set_protobuf_name(lamss::core::LegacyNodeReport::descriptor()->full_name());
            auto& create = *entry.add_create();
            create.set_technique(goby::moos::protobuf::TranslatorEntry::
                                     TECHNIQUE_COMMA_SEPARATED_KEY_EQUALS_VALUE_PAIRS);
            create.set_moos_var("NODE_REPORT");
            auto& publish = *entry.add_publish();
            publish.set_technique(goby::moos::protobuf::TranslatorEntry::
                                      TECHNIQUE_COMMA_SEPARATED_KEY_EQUALS_VALUE_PAIRS);
            publish.set_moos_var("NODE_REPORT");
            translator_.add_entry(entry);
        }

        this->moos().add_trigger(
            "NODE_REPORT",
            [&](const CMOOSMsg& moos_msg)
            {
                std::map<std::string, CMOOSMsg> moos_msgs = {{moos_msg.GetKey(), moos_msg}};
                auto pb_msg =
                    translator_.moos_to_protobuf<std::shared_ptr<google::protobuf::Message>>(
                        moos_msgs, lamss::core::LegacyNodeReport::descriptor()->full_name());

                auto nr = std::dynamic_pointer_cast<lamss::core::LegacyNodeReport>(pb_msg);
                if (nr->has_time() && !nr->has_utc_time())
                    nr->set_utc_time(nr->time());
                else if (nr->has_utc_time() && !nr->has_time())
                    nr->set_time(nr->utc_time());
                // pNodeReporter writes DEP rather than DEPTH
                double depth;
                if (!nr->has_depth() &&
                    goby::moos::val_from_string(depth, moos_msg.GetString(), "DEP"))
                    nr->set_depth(depth);

                this->goby().interprocess().publish<lamss::core::groups::node_report>(nr);
                if (nr->has_lat() && nr->has_lon() && std::isfinite(nr->lat()) &&
                    std::isfinite(nr->lon()))
                    this->goby()
                        .interprocess()
                        .publish<goby::middleware::frontseat::groups::node_status>(
                            node_status(*nr));
            });

        this->goby()
            .interprocess()
            .subscribe<lamss::core::groups::node_report_out, lamss::core::LegacyNodeReport>(
                [this](const lamss::core::LegacyNodeReport& nr)
                {
                    std::multimap<std::string, CMOOSMsg> moos_msgs =
                        translator_.protobuf_to_moos(nr);
                    for (auto moos_msg_p : moos_msgs) this->moos().comms().Post(moos_msg_p.second);
                });
    }

  private:
    // For Goby clients of node positions, such as goby_liaison's map
    static goby::middleware::frontseat::protobuf::NodeStatus
    node_status(const lamss::core::LegacyNodeReport& nr)
    {
        goby::middleware::frontseat::protobuf::NodeStatus status;
        status.set_time(nr.time());
        status.set_name(nr.name());
        std::string type = nr.type();
        boost::algorithm::to_upper(type);
        goby::middleware::frontseat::protobuf::VehicleType vehicle_type;
        if (goby::middleware::frontseat::protobuf::VehicleType_Parse(type, &vehicle_type))
            status.set_type(vehicle_type);
        status.mutable_global_fix()->set_lat(nr.lat());
        status.mutable_global_fix()->set_lon(nr.lon());
        if (nr.has_depth())
            status.mutable_global_fix()->set_depth(nr.depth());
        if (nr.has_x() && nr.has_y())
        {
            status.mutable_local_fix()->set_x(nr.x());
            status.mutable_local_fix()->set_y(nr.y());
            if (nr.has_depth())
                status.mutable_local_fix()->set_z(-nr.depth());
        }
        status.mutable_pose()->set_heading(nr.hdg());
        status.mutable_speed()->set_over_ground(nr.spd());
        return status;
    }

    goby::moos::MOOSTranslator translator_;
};

class ViewGeometryTranslation : public goby::moos::Translator
{
  public:
    ViewGeometryTranslation(const goby::apps::moos::protobuf::GobyMOOSGatewayConfig& cfg)
        : goby::moos::Translator(cfg)
    {
        this->goby()
            .interprocess()
            .subscribe<lamss::core::groups::view_geometry, lamss::core::ViewCircle>(
                [this](const lamss::core::ViewCircle& circle)
                {
                    XYCircle ivp_circle(circle.center_x(), circle.center_y(), circle.radius());
                    ivp_circle.set_active(circle.active());

                    if (circle.has_label())
                        ivp_circle.set_label(circle.label());
                    this->moos().comms().Notify("VIEW_CIRCLE", ivp_circle.get_spec());
                });

        this->goby()
            .interprocess()
            .subscribe<lamss::core::groups::view_geometry, lamss::core::VIEW_SEGLIST,
                       goby::middleware::MarshallingScheme::PROTOBUF>(
                [this](const lamss::core::VIEW_SEGLIST& seglist)
                {
                    XYSegList ivp_seglist;
                    ivp_seglist.set_color("edge", "darkred");
                    ivp_seglist.set_color("vertex", "darkred");

                    // for GEOV
                    std::stringstream old_view_polygon;
                    old_view_polygon << "active,true:label," << seglist.label()
                                     << ":edge_size,0:vertex_size,0";

                    for (int i = 0; i < std::min(seglist.point_x_size(), seglist.point_y_size());
                         ++i)
                    {
                        ivp_seglist.add_vertex(seglist.point_x(i), seglist.point_y(i));
                        old_view_polygon << ":" << seglist.point_x(i) << "," << seglist.point_y(i);
                    }

                    ivp_seglist.set_active(seglist.point_x_size() > 0);

                    if (seglist.has_label())
                        ivp_seglist.set_label(seglist.label());
                    this->moos().comms().Notify("VIEW_SEGLIST", ivp_seglist.get_spec());

                    this->moos().comms().Notify("OLD_VIEW_POLYGON", old_view_polygon.str());
                });
    }
};

#ifdef LAMSS_HAS_GOBY_MAP
// Drawing variables to goby.middleware.protobuf.map.Feature, for goby_liaison's map
class MapFeatureTranslation : public goby::moos::Translator
{
  public:
    MapFeatureTranslation(const goby::apps::moos::protobuf::GobyMOOSGatewayConfig& cfg)
        : goby::moos::Translator(cfg)
    {
        using namespace lamss::core::map;
        add("OLD_VIEW_POINT", from_old_view_point);
        add("OLD_VIEW_POLYGON",
            [](const std::string& s) { return from_old_view_seglist(s, true); });
        add("OLD_VIEW_SEGLIST",
            [](const std::string& s) { return from_old_view_seglist(s, false); });
        add("VIEW_CIRCLE", from_view_circle);
        add("MAP_FEATURE", from_text);
    }

  private:
    template <typename Convert> void add(const std::string& moos_var, Convert convert)
    {
        this->moos().add_trigger(
            moos_var,
            [this, moos_var, convert](const CMOOSMsg& msg)
            {
                auto feature = convert(msg.GetString());
                if (!feature)
                {
                    goby::glog.is_warn() && goby::glog << "No map feature from " << moos_var << ": "
                                                       << msg.GetString() << std::endl;
                    return;
                }
                this->goby().interprocess().publish<goby::middleware::map::groups::feature>(
                    *feature);
            });
    }
};
#endif

extern "C"
{
    void goby3_moos_gateway_load(
        goby::zeromq::MultiThreadApplication<goby::apps::moos::protobuf::GobyMOOSGatewayConfig>*
            handler)
    {
        handler->launch_thread<pAcommsHandlerMultiplexTranslation>();
        handler->launch_thread<NavStatusTranslation>();
        handler->launch_thread<NodeReportTranslation>();
        handler->launch_thread<ViewGeometryTranslation>();
#ifdef LAMSS_HAS_GOBY_MAP
        handler->launch_thread<MapFeatureTranslation>();
#endif
    }

    void goby3_moos_gateway_unload(
        goby::zeromq::MultiThreadApplication<goby::apps::moos::protobuf::GobyMOOSGatewayConfig>*
            handler)
    {
        handler->join_thread<pAcommsHandlerMultiplexTranslation>();
        handler->join_thread<NavStatusTranslation>();
        handler->join_thread<NodeReportTranslation>();
        handler->join_thread<ViewGeometryTranslation>();
#ifdef LAMSS_HAS_GOBY_MAP
        handler->join_thread<MapFeatureTranslation>();
#endif
    }
}
