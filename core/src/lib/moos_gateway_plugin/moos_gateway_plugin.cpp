// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cmath>
#include <functional>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <thread>

#include <MOOS/libMOOS/Comms/MOOSAsyncCommClient.h>
#include <MOOS/libMOOS/Utils/MOOSUtilityFunctions.h>
#include <boost/algorithm/string/case_conv.hpp>
#include <boost/units/systems/si/frequency.hpp>

#include <ivp/XYCircle.h>
#include <ivp/XYSegList.h>

#include "goby/middleware/frontseat/groups.h"
#include "goby/middleware/marshalling/cstr.h"
#include "goby/middleware/marshalling/protobuf.h"
#include "goby/middleware/protobuf/frontseat_data.pb.h"

#include "goby/moos/moos_protobuf_helpers.h"
#include "goby/moos/moos_string.h"
#include "goby/moos/moos_translator.h"
#include "goby/moos/protobuf/goby_moos_app.pb.h"
#include "goby/moos/protobuf/moos_gateway_config.pb.h"
#include "goby/moos/protobuf/pAcommsHandler_config.pb.h"
#include "goby/time/system_clock.h"
#include "goby/time/types.h"
#include "goby/zeromq/application/multi_thread.h"
#include "goby/zeromq/application/simple_thread.h"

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

using goby::apps::moos::protobuf::GobyMOOSGatewayConfig;

// Like goby::moos::Translator, but it connects to the MOOSDB on its first loop() rather than in
// its constructor, whose MOOS thread could register the triggers while the derived class's
// constructor is still adding them to the map
class Translator : public goby::zeromq::SimpleThread<GobyMOOSGatewayConfig>
{
  public:
    explicit Translator(const GobyMOOSGatewayConfig& cfg)
        : goby::zeromq::SimpleThread<GobyMOOSGatewayConfig>(cfg, 10 * boost::units::si::hertz)
    {
        goby::moos::protobuf::GobyMOOSAppConfig moos_cfg;
        if (cfg.moos().has_use_binary_protobuf())
            moos_cfg.set_use_binary_protobuf(cfg.moos().use_binary_protobuf());
        if (cfg.moos().moos_parser_technique())
            moos_cfg.set_moos_parser_technique(cfg.moos().moos_parser_technique());
        goby::moos::set_moos_technique(moos_cfg);

        if (cfg.app().simulation().time().use_sim_time())
            SetMOOSTimeWarp(cfg.app().simulation().time().warp_factor());
    }

  protected:
    goby::zeromq::SimpleThread<GobyMOOSGatewayConfig>& goby() { return *this; }
    CMOOSCommClient& comms() { return comms_; }

    // constructors only: once connected, the MOOS thread reads the map
    void add_trigger(const std::string& moos_var, std::function<void(const CMOOSMsg&)> func)
    {
        triggers_.emplace(moos_var, std::move(func));
    }

  private:
    void loop() override
    {
        if (!started_)
        {
            started_ = true;
            std::stringstream name;
            name << "lamss::moos_gateway_plugin::" << std::this_thread::get_id();
            comms_.SetOnConnectCallBack(&Translator::on_connect, this);
            comms_.Run(cfg().moos().server(), cfg().moos().port(), name.str());
        }

        auto now = goby::time::SystemClock::now();
        if (now > next_time_publish_)
        {
            // older MOOSDBs disconnect on time warp without regular comms
            std::stringstream ss;
            ss << std::setprecision(std::numeric_limits<double>::digits10)
               << "moostime=" << MOOSTime()
               << ",gobytime=" << goby::time::SystemClock::now<goby::time::SITime>().value();
            comms_.Notify("GOBY_MOOS_TRANSLATOR_TIME", ss.str());
            next_time_publish_ += std::chrono::seconds(1);
        }

        MOOSMSG_LIST moos_msgs;
        comms_.Fetch(moos_msgs);
        for (const CMOOSMsg& msg : moos_msgs)
        {
            auto it = triggers_.find(msg.GetKey());
            if (it != triggers_.end())
                it->second(msg);
        }
    }

    static bool on_connect(void* translator)
    {
        auto* self = static_cast<Translator*>(translator);
        for (const auto& trigger : self->triggers_) self->comms_.Register(trigger.first);
        return true;
    }

    std::map<std::string, std::function<void(const CMOOSMsg&)>> triggers_;
    goby::time::SystemClock::time_point next_time_publish_{goby::time::SystemClock::now()};
    bool started_{false};
    // last, so it is destroyed first and its threads stop before the triggers go
    MOOS::MOOSAsyncCommClient comms_;
};

// LegacyNodeReport's MOOS form; goby::moos::MOOSTranslator would do the same, but each one
// fills a process-wide algorithm table without a lock, as goby's coroner plugin does on its thread
using KeyValuePairs = goby::moos::MOOSTranslation<
    goby::moos::protobuf::TranslatorEntry::TECHNIQUE_COMMA_SEPARATED_KEY_EQUALS_VALUE_PAIRS>;

class pAcommsHandlerMultiplexTranslation : public Translator
{
  public:
    pAcommsHandlerMultiplexTranslation(const GobyMOOSGatewayConfig& cfg) : Translator(cfg)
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
                    comms().Post(moos_msg);
                });

        add_trigger(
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

        add_trigger(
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

        add_trigger(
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

        add_trigger(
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
                        comms().Notify(boost::to_upper_copy(message.name()) + "_GPS_IN",
                                       message.msg().raw());
                    }
                });
    }
};

class NavStatusTranslation : public Translator
{
  public:
    NavStatusTranslation(const GobyMOOSGatewayConfig& cfg) : Translator(cfg)
    {
        add_trigger(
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

class NodeReportTranslation : public Translator
{
  public:
    NodeReportTranslation(const GobyMOOSGatewayConfig& cfg) : Translator(cfg)
    {
        add_trigger("NODE_REPORT",
                    [this](const CMOOSMsg& moos_msg)
                    {
                        auto nr = std::make_shared<lamss::core::LegacyNodeReport>();
                        KeyValuePairs::parse(moos_msg.GetString(), nr.get());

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
                    std::string serialized;
                    KeyValuePairs::serialize(&serialized, nr);
                    CMOOSMsg moos_msg = goby::moos::MOOSTranslator::make_moos_msg(
                        "NODE_REPORT", serialized, false,
                        goby::moos::protobuf::TranslatorEntry::
                            TECHNIQUE_COMMA_SEPARATED_KEY_EQUALS_VALUE_PAIRS,
                        nr.GetDescriptor()->full_name());
                    comms().Post(moos_msg);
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
};

class ViewGeometryTranslation : public Translator
{
  public:
    ViewGeometryTranslation(const GobyMOOSGatewayConfig& cfg) : Translator(cfg)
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
                    comms().Notify("VIEW_CIRCLE", ivp_circle.get_spec());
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
                    comms().Notify("VIEW_SEGLIST", ivp_seglist.get_spec());

                    comms().Notify("OLD_VIEW_POLYGON", old_view_polygon.str());
                });
    }
};

#ifdef LAMSS_HAS_GOBY_MAP
// Drawing variables to goby.middleware.protobuf.map.Feature, for goby_liaison's map
class MapFeatureTranslation : public Translator
{
  public:
    explicit MapFeatureTranslation(const GobyMOOSGatewayConfig& cfg) : Translator(cfg)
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
        add_trigger(moos_var,
                    [this, moos_var, convert](const CMOOSMsg& msg)
                    {
                        auto feature = convert(msg.GetString());
                        if (!feature)
                        {
                            goby::glog.is_warn() && goby::glog << "No map feature from " << moos_var
                                                               << ": " << msg.GetString()
                                                               << std::endl;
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
