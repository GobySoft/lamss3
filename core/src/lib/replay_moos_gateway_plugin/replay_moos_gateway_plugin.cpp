// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include <deque>

#include <MOOS/libMOOS/Comms/MOOSAsyncCommClient.h>
#include <boost/units/systems/si/frequency.hpp>

#include "goby/middleware/marshalling/protobuf.h"
#include "goby/moos/protobuf/moos_gateway_config.pb.h"
#include "goby/util/debug_logger.h"
#include "goby/zeromq/application/multi_thread.h"
#include "goby/zeromq/application/simple_thread.h"

#include "lamss/core/groups.h"
#include "lamss/core/moos_translator.h"
#include "lamss/core/moos_variable.pb.h"

using goby::glog;
using goby::apps::moos::protobuf::GobyMOOSGatewayConfig;

// Posts each recorded MOOS variable (lamss.core.MOOSVariable on lamss::replay::moos or a subgroup
// of it) to the MOOSDB under its own key, now, with the recorded source as the source aux
class ReplayMOOSPoster : public goby::zeromq::SimpleThread<GobyMOOSGatewayConfig>
{
  public:
    explicit ReplayMOOSPoster(const GobyMOOSGatewayConfig& cfg)
        : goby::zeromq::SimpleThread<GobyMOOSGatewayConfig>(cfg, 10 * boost::units::si::hertz)
    {
        interprocess().subscribe_regex(
            [this](const std::vector<unsigned char>& data, int /*scheme*/,
                   const std::string& /*type*/, const goby::middleware::Group& /*group*/)
            {
                lamss::core::MOOSVariable variable;
                if (!variable.ParseFromArray(data.data(), data.size()))
                {
                    glog.is_warn() && glog << "Failed to parse a lamss.core.MOOSVariable"
                                           << std::endl;
                    return;
                }
                pending_.push_back(std::move(variable));
                post_pending();
            },
            {goby::middleware::MarshallingScheme::PROTOBUF}, "^lamss\\.core\\.MOOSVariable$",
            "^" + std::string(lamss::core::groups::replay_moos) + "(::.*)?$");
    }

  private:
    void loop() override
    {
        if (!started_)
        {
            started_ = true;
            comms_.Run(cfg().moos().server(), cfg().moos().port(), lamss::core::replay_moos_client);
        }
        MOOSMSG_LIST discard;
        comms_.Fetch(discard);
        post_pending();
    }

    // held until the MOOSDB is connected, so a replay that starts first loses nothing
    void post_pending()
    {
        if (!comms_.IsConnected())
            return;
        for (const auto& variable : pending_)
        {
            const auto& aux = variable.source();
            if (variable.has_dvalue())
                comms_.Notify(variable.key(), variable.dvalue(), aux);
            else
                comms_.Notify(variable.key(), variable.svalue(), aux);
        }
        pending_.clear();
    }

    std::deque<lamss::core::MOOSVariable> pending_;
    bool started_{false};
    MOOS::MOOSAsyncCommClient comms_;
};

extern "C"
{
    void
    goby3_moos_gateway_load(goby::zeromq::MultiThreadApplication<GobyMOOSGatewayConfig>* handler)
    {
        handler->launch_thread<ReplayMOOSPoster>();
    }

    void
    goby3_moos_gateway_unload(goby::zeromq::MultiThreadApplication<GobyMOOSGatewayConfig>* handler)
    {
        handler->join_thread<ReplayMOOSPoster>();
    }
}
