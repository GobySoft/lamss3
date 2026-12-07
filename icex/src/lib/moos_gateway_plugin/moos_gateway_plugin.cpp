// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include <chrono>
#include <optional>

#include <dccl/binary.h>

#include "goby/acomms/protobuf/modem_message.pb.h"
#include "goby/acomms/protobuf/queue.pb.h"
#include "goby/middleware/marshalling/cstr.h"
#include "goby/middleware/marshalling/protobuf.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "goby/moos/moos_translator.h"
#include "goby/moos/protobuf/pAcommsHandler_config.pb.h"
#include "goby/time/steady_clock.h"
#include "goby/zeromq/application/multi_thread.h"

#include "lamss/core/moos_translator.h"
#include "lamss/icex/groups.h"
#include "lamss/icex/icex_tracking.pb.h"

using goby::apps::moos::protobuf::GobyMOOSGatewayConfig;
namespace groups = lamss::icex::groups;

// The receive depths the topside's simulated buoys report, and pAcommsHandler's state for the
// Liaison ICEX tab, which in a replay comes from the recording
class ICEXTranslation : public lamss::core::Translator
{
  public:
    ICEXTranslation(const GobyMOOSGatewayConfig& cfg) : lamss::core::Translator(cfg)
    {
        goby()
            .interprocess()
            .subscribe<groups::icex_transmit_change_notification,
                       lamss::icex::TransmitChangeNotification>(
                [this](const lamss::icex::TransmitChangeNotification& notification)
                {
                    // receive(0) is the hydrohole
                    for (int i = 1, n = notification.receive_size(); i < n; ++i)
                        comms().Notify("ICEX_HYDROPHONE_RX_DEPTH_H" + std::to_string(i),
                                       notification.receive(i).depth_with_units() /
                                           boost::units::si::meters);
                });

        goby().interprocess().subscribe<groups::acomms_config_request, std::string>(
            [this](const std::string& request)
            {
                comms().Notify("ACOMMS_CONFIG_REQUEST", request);
                if (recorded_config_ && !pAcommsHandler_answers_)
                    goby().interprocess().publish<groups::acomms_config_response>(
                        *recorded_config_);
            });

        // a replay has no pAcommsHandler, so the recorded configuration answers the Liaison tab
        goby()
            .interprocess()
            .subscribe<groups::acomms_config_response,
                       goby::apps::moos::protobuf::pAcommsHandlerConfig>(
                [this](const goby::apps::moos::protobuf::pAcommsHandlerConfig& acomms_config)
                {
                    if (!pAcommsHandler_answers_)
                        recorded_config_ = acomms_config;
                });

        // asked for once pAcommsHandler is up, so the configuration is in every recording
        add_trigger("PACOMMSHANDLER_STATUS",
                    [this](const CMOOSMsg&)
                    {
                        auto now = goby::time::SteadyClock::now();
                        if (pAcommsHandler_answers_ || now < next_config_request_)
                            return;
                        comms().Notify("ACOMMS_CONFIG_REQUEST", "goby_moos_gateway");
                        next_config_request_ = now + std::chrono::seconds(5);
                    });

        goby()
            .interprocess()
            .subscribe<groups::acomms_queue_flush, goby::acomms::protobuf::QueueFlush>(
                [this](const goby::acomms::protobuf::QueueFlush& flush)
                {
                    std::string serialized;
                    bool is_binary = serialize_for_moos(&serialized, flush);
                    CMOOSMsg moos_msg = goby::moos::MOOSTranslator::make_moos_msg(
                        "ACOMMS_FLUSH_QUEUE", serialized, is_binary, goby::moos::moos_technique,
                        flush.GetDescriptor()->full_name());
                    comms().Post(moos_msg);
                });

        add_trigger("ACOMMS_CONFIG",
                    [this](const CMOOSMsg& msg)
                    {
                        goby::apps::moos::protobuf::pAcommsHandlerConfig acomms_config;
                        acomms_config.ParseFromString(dccl::b64_decode(msg.GetString()));
                        pAcommsHandler_answers_ = true;
                        goby().interprocess().publish<groups::acomms_config_response>(
                            acomms_config);
                    });

        add_trigger("ACOMMS_QSIZE",
                    [this](const CMOOSMsg& msg)
                    {
                        goby::acomms::protobuf::QueueSize qsize;
                        parse_for_moos(msg.GetString(), &qsize);
                        goby().interprocess().publish<groups::acomms_queue_size>(qsize);
                    });

        add_trigger("ACOMMS_QUEUE_RECEIVE",
                    [this](const CMOOSMsg& msg)
                    {
                        auto pb_msg = dynamic_parse_for_moos(msg.GetString());
                        if (!pb_msg)
                        {
                            goby::glog.is_warn() && goby::glog << "Failed to parse message: "
                                                               << msg.GetString() << std::endl;
                            return;
                        }
                        goby().interprocess().publish<groups::acomms_queue_receive>(pb_msg);
                    });

        add_trigger("ACOMMS_MODEM_TRANSMIT",
                    [this](const CMOOSMsg& msg)
                    {
                        goby::acomms::protobuf::ModemTransmission tx_msg;
                        parse_for_moos(msg.GetString(), &tx_msg);
                        goby().interprocess().publish<groups::acomms_modem_transmit>(tx_msg);
                    });

        add_trigger("ACOMMS_MODEM_RECEIVE",
                    [this](const CMOOSMsg& msg)
                    {
                        goby::acomms::protobuf::ModemTransmission rx_msg;
                        parse_for_moos(msg.GetString(), &rx_msg);
                        goby().interprocess().publish<groups::acomms_modem_receive>(rx_msg);
                    });
    }

  private:
    bool pAcommsHandler_answers_{false};
    std::optional<goby::apps::moos::protobuf::pAcommsHandlerConfig> recorded_config_;
    goby::time::SteadyClock::time_point next_config_request_{};
};

extern "C"
{
    void
    goby3_moos_gateway_load(goby::zeromq::MultiThreadApplication<GobyMOOSGatewayConfig>* handler)
    {
        handler->launch_thread<ICEXTranslation>();
    }

    void
    goby3_moos_gateway_unload(goby::zeromq::MultiThreadApplication<GobyMOOSGatewayConfig>* handler)
    {
        handler->join_thread<ICEXTranslation>();
    }
}
