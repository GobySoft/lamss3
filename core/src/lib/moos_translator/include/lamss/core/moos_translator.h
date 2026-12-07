// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LAMSS_CORE_MOOS_TRANSLATOR_H
#define LAMSS_CORE_MOOS_TRANSLATOR_H

#include <functional>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <thread>

#include <MOOS/libMOOS/Comms/MOOSAsyncCommClient.h>
#include <MOOS/libMOOS/Utils/MOOSUtilityFunctions.h>
#include <boost/units/systems/si/frequency.hpp>

#include "goby/moos/moos_protobuf_helpers.h"
#include "goby/moos/protobuf/goby_moos_app.pb.h"
#include "goby/moos/protobuf/moos_gateway_config.pb.h"
#include "goby/time/system_clock.h"
#include "goby/time/types.h"
#include "goby/zeromq/application/simple_thread.h"

namespace lamss
{
namespace core
{
// The MOOS client name of the replay gateway plugin. The converted log already holds the Goby form
// of what it posts, so translating its posts again would publish them twice.
constexpr const char* replay_moos_client{"lamss::replay::moos"};

// Like goby::moos::Translator, but it connects to the MOOSDB on its first loop() rather than in
// its constructor, whose MOOS thread could register the triggers while the derived class's
// constructor is still adding them to the map
class Translator
    : public goby::zeromq::SimpleThread<goby::apps::moos::protobuf::GobyMOOSGatewayConfig>
{
  public:
    explicit Translator(const goby::apps::moos::protobuf::GobyMOOSGatewayConfig& cfg)
        : goby::zeromq::SimpleThread<goby::apps::moos::protobuf::GobyMOOSGatewayConfig>(
              cfg, 10 * boost::units::si::hertz)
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
    goby::zeromq::SimpleThread<goby::apps::moos::protobuf::GobyMOOSGatewayConfig>& goby()
    {
        return *this;
    }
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
            if (msg.GetSource() == replay_moos_client)
                continue;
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
} // namespace core
} // namespace lamss

#endif
