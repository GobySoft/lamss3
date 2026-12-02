// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include "goby/middleware/marshalling/protobuf.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "goby/moos/moos_translator.h"
#include "goby/zeromq/application/multi_thread.h"

#include "lamss/core/moos_translator.h"
#include "lamss/virtual_ocean/groups.h"
#include "lamss/virtual_ocean/modem_sim.pb.h"
#include "netsim/messages/netsim.pb.h"

using goby::apps::moos::protobuf::GobyMOOSGatewayConfig;

// links liblamss_virtual_ocean_protobuf, whose TransmitGroupVelocity the MOOS strings name
lamss::virtual_ocean::TransmitGroupVelocity unused;

namespace
{
void publish_parsed(const CMOOSMsg& msg,
                    const std::function<void(std::shared_ptr<google::protobuf::Message>)>& publish)
{
    auto pb_msg = dynamic_parse_for_moos(msg.GetString());
    if (pb_msg)
        publish(pb_msg);
    else
        goby::glog.is_warn() && goby::glog << "Failed to parse " << msg.GetKey() << ": "
                                           << msg.GetString() << std::endl;
}
} // namespace

// uSimModemRange's group velocities and the optimizer's requests to the virtual ocean
class NetSimTranslation : public lamss::core::Translator
{
  public:
    NetSimTranslation(const GobyMOOSGatewayConfig& cfg) : lamss::core::Translator(cfg)
    {
        namespace groups = lamss::virtual_ocean::groups;
        add_trigger("TRANSMISSION_GRP_VEL",
                    [this](const CMOOSMsg& msg)
                    {
                        publish_parsed(
                            msg, [this](std::shared_ptr<google::protobuf::Message> m)
                            { goby().interprocess().publish<groups::transmission_grp_vel>(m); });
                    });

        add_trigger("PERFORMANCE_RESPONSE",
                    [this](const CMOOSMsg& msg)
                    {
                        publish_parsed(
                            msg, [this](std::shared_ptr<google::protobuf::Message> m)
                            { goby().interprocess().publish<groups::objfunc_response>(m); });
                    });

        goby().interprocess().subscribe<groups::objfunc_request, netsim::protobuf::ObjFuncRequest>(
            [this](const netsim::protobuf::ObjFuncRequest& request)
            {
                std::string serialized;
                bool is_binary = serialize_for_moos(&serialized, request);
                CMOOSMsg moos_msg = goby::moos::MOOSTranslator::make_moos_msg(
                    "PERFORMANCE_REQUEST", serialized, is_binary, goby::moos::moos_technique,
                    request.GetDescriptor()->full_name());
                comms().Post(moos_msg);
            });
    }
};

extern "C"
{
    void
    goby3_moos_gateway_load(goby::zeromq::MultiThreadApplication<GobyMOOSGatewayConfig>* handler)
    {
        handler->launch_thread<NetSimTranslation>();
    }

    void
    goby3_moos_gateway_unload(goby::zeromq::MultiThreadApplication<GobyMOOSGatewayConfig>* handler)
    {
        handler->join_thread<NetSimTranslation>();
    }
}
