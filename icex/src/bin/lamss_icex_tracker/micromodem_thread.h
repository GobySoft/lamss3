// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "goby/middleware/marshalling/protobuf.h"

#include "goby/acomms/modemdriver/driver_exception.h"
#include "goby/acomms/modemdriver/mm_driver.h"
#include "goby/acomms/modemdriver/udp_driver.h"
#include "goby/time/io.h"
#include "goby/zeromq/application/multi_thread.h"

#include "lamss/core/groups.h"
#include "lamss/core/tagged_acomms.pb.h"
#include "lamss/icex/groups.h"

namespace lamss
{
constexpr int hydrohole_index = 0;

inline std::string beacon_name_from_driver_index(int index)
{
    if (index == hydrohole_index)
        return "hydrohole";
    else
        return "h" + std::to_string(index);
}

template <int mm_index>
class ICEXTrackerMicroModemThread
    : public goby::zeromq::SimpleThread<goby::acomms::protobuf::DriverConfig>
{
  public:
    ICEXTrackerMicroModemThread(const goby::acomms::protobuf::DriverConfig& cfg);
    ~ICEXTrackerMicroModemThread();

  private:
    void loop() override;
    std::string beacon_name() { return beacon_name_from_driver_index(mm_index); }

    void startup_driver();
    void driver_reset();

    bool driver_running() { return driver_ && driver_started_; }

  private:
    std::unique_ptr<goby::acomms::ModemDriverBase> driver_;
    goby::time::SystemClock::time_point restart_time_;
    const goby::time::SystemClock::duration restart_wait_{std::chrono::seconds(30)};

    std::string glog_thread_group_{"MicroModemThread::" + std::to_string(mm_index + 1)};

    std::string data_buffer_;

    std::uint32_t last_udp_frame_start_{0};
    std::uint32_t last_micromodem_frame_start_{0};

    bool driver_started_{false};

}; // namespace lamss
} // namespace lamss

template <int mm_index>
lamss::ICEXTrackerMicroModemThread<mm_index>::ICEXTrackerMicroModemThread(
    const goby::acomms::protobuf::DriverConfig& config)
    : goby::zeromq::SimpleThread<goby::acomms::protobuf::DriverConfig>(config,
                                                                       10 * boost::units::si::hertz)

{
    goby::glog.add_group(glog_thread_group_, goby::util::Colors::yellow);
    switch (cfg().driver_type())
    {
        default: throw(std::runtime_error("Invalid driver_type")); break;
        case goby::acomms::protobuf::DRIVER_WHOI_MICROMODEM:
            driver_.reset(new goby::acomms::MMDriver);
            break;

        case goby::acomms::protobuf::DRIVER_UDP: driver_.reset(new goby::acomms::UDPDriver); break;
    }

    driver_->signal_receive.connect(
        [this](const goby::acomms::protobuf::ModemTransmission& message)
        {
            auto index_msg = std::make_shared<lamss::core::NamedModemTransmission>();
            index_msg->set_index(mm_index);
            index_msg->set_name(beacon_name());
            *index_msg->mutable_msg() = message;

            // re-align frame counts between udp driver and micromodem driver
            for (int i = 0, n = message.acked_frame_size(); i < n; ++i)
                index_msg->mutable_msg()->set_acked_frame(i, message.acked_frame(i) +
                                                                 last_udp_frame_start_ -
                                                                 last_micromodem_frame_start_);

            this->interprocess().template publish<lamss::icex::groups::icex_tracker_mm_rx>(
                index_msg);
        });

    driver_->signal_raw_outgoing.connect(
        [this](const goby::acomms::protobuf::ModemRaw& message)
        {
            auto index_msg = std::make_shared<lamss::core::NamedModemRaw>();
            index_msg->set_index(mm_index);
            index_msg->set_name(beacon_name());
            *index_msg->mutable_msg() = message;
            this->interprocess().template publish<lamss::core::groups::acomms_raw_out>(index_msg);
        });

    driver_->signal_raw_incoming.connect(
        [this](const goby::acomms::protobuf::ModemRaw& message)
        {
            auto index_msg = std::make_shared<lamss::core::NamedModemRaw>();
            index_msg->set_index(mm_index);
            index_msg->set_name(beacon_name());
            *index_msg->mutable_msg() = message;
            this->interprocess().template publish<lamss::core::groups::acomms_raw_in>(index_msg);
        });

    driver_->signal_data_request.connect(
        [this](goby::acomms::protobuf::ModemTransmission* msg)
        {
            if (!data_buffer_.empty())
            {
                if (msg->frame_size() == 0)
                    msg->add_frame();

                if (msg->frame(0).size() + data_buffer_.size() > msg->max_frame_bytes())
                {
                    goby::glog.is_warn() && goby::glog << group(glog_thread_group_)
                                                       << "Received data request that wants less "
                                                          "data than we have (requested: "
                                                       << msg->max_frame_bytes()
                                                       << ", buffered (including ack size): "
                                                       << msg->frame(0).size() + data_buffer_.size()
                                                       << "." << std::endl;
                }
                else
                {
                    if (cfg().driver_type() == goby::acomms::protobuf::DRIVER_WHOI_MICROMODEM &&
                        mm_index == hydrohole_index)
                    {
                        // normal data packet with MicroModem starts with frame 0
                        last_micromodem_frame_start_ = 0;
                    }
                    else
                    {
                        last_micromodem_frame_start_ = msg->frame_start();
                    }

                    *msg->mutable_frame(0) += data_buffer_;
                    data_buffer_.clear();
                }
            }
            else
            {
                goby::glog.is_warn() && goby::glog << group(glog_thread_group_)
                                                   << "Received data request but we have no data "
                                                      "buffered...this shouldn't happen."
                                                   << std::endl;
            }

            goby::glog.is_debug2() && goby::glog << group(glog_thread_group_)
                                                 << "Message after data request: "
                                                 << msg->ShortDebugString() << std::endl;
        });

    this->interthread()
        .template subscribe<lamss::icex::groups::icex_tracker_mm_tx,
                            lamss::core::NamedModemTransmission>(
            [this](const lamss::core::NamedModemTransmission& indexed_message)
            {
                if (indexed_message.index() == mm_index)
                {
                    if (indexed_message.msg().type() ==
                        goby::acomms::protobuf::ModemTransmission::ACK)
                    {
                        goby::glog.is_debug1() &&
                            goby::glog << group(glog_thread_group_)
                                       << "Received ACK (ignoring, as this is handled "
                                          "directly by the MicroModem drivers)"
                                       << std::endl;
                        return;
                    }

                    goby::glog.is_debug1() && goby::glog << group(glog_thread_group_)
                                                         << "Received data to transmit"
                                                         << std::endl;

                    goby::acomms::protobuf::ModemTransmission msg = indexed_message.msg();

                    // record udp frame start
                    last_udp_frame_start_ = msg.frame_start();

                    goby::glog.is_debug2() && goby::glog << group(glog_thread_group_)
                                                         << "Data: " << msg.ShortDebugString()
                                                         << std::endl;

                    // rewrite src
                    msg.set_src(cfg().modem_id());

                    // we have to use signal_data_request with MMDriver in application ACK mode, so buffer this here
                    if (msg.frame_size() == 1)
                    {
                        data_buffer_ = msg.frame(0);
                    }
                    else if (msg.frame_size() == 0)
                    {
                        goby::glog.is_warn() && goby::glog << "Received transmit with no data"
                                                           << std::endl;
                        return;
                    }
                    else
                    {
                        goby::glog.is_warn() && goby::glog
                                                    << "Received transmit with more than one data "
                                                       "frame: not supported by icex_tracker"
                                                    << std::endl;
                        return;
                    }

                    if (mm_index == hydrohole_index)
                    {
                        if (msg.type() ==
                                goby::acomms::protobuf::ModemTransmission::DRIVER_SPECIFIC &&
                            msg.GetExtension(goby::acomms::micromodem::protobuf::transmission)
                                    .type() ==
                                goby::acomms::micromodem::protobuf::MICROMODEM_FLEXIBLE_DATA)
                        {
                            // old style transmit
                            msg.set_type(goby::acomms::protobuf::ModemTransmission::DATA);
                        }
                    }
                    else
                    {
                        const int max_mm_app_ack_size =
                            21; // bytes, max size of goby.acomms.micromodem.protobuf.MMApplicationAck

                        msg.set_max_frame_bytes(msg.max_frame_bytes() + max_mm_app_ack_size);
                    }

                    // remove the frame - we'll add it back when the data request is called
                    msg.clear_frame();

                    if (driver_running())
                        driver_->handle_initiate_transmission(msg);
                }
            });

    if (mm_index != hydrohole_index) // no dynamic configuration for hydrohole modem
    {
        this->interthread()
            .template subscribe<lamss::icex::groups::icex_tracker_mm_cfg,
                                goby::acomms::protobuf::DriverConfig>(
                [this](const goby::acomms::protobuf::DriverConfig& cfg)
                {
                    if (driver_running())
                        driver_->update_cfg(cfg);
                });
    }

    startup_driver();
}

template <int mm_index> void lamss::ICEXTrackerMicroModemThread<mm_index>::startup_driver()
{
    try
    {
        driver_->startup(cfg());
        driver_started_ = true;
    }
    catch (goby::acomms::ModemDriverException& e)
    {
        goby::glog.is_warn() && goby::glog << group(glog_thread_group_) << "Driver " << mm_index
                                           << " had an exception on startup: " << e.what()
                                           << std::endl;
        driver_reset();
    }
}

template <int mm_index> void lamss::ICEXTrackerMicroModemThread<mm_index>::driver_reset()
{
    driver_->shutdown();
    driver_started_ = false;
    restart_time_ = goby::time::SystemClock::now() + restart_wait_;

    using goby::time::operator<<;
    goby::glog.is_warn() && goby::glog << group(glog_thread_group_) << "Restarting driver at "
                                       << restart_time_ << std::endl;
}

template <int mm_index> void lamss::ICEXTrackerMicroModemThread<mm_index>::loop()
{
    try
    {
        if (driver_running())
            driver_->do_work();
        else if (goby::time::SystemClock::now() > restart_time_)
            startup_driver();
    }
    catch (goby::acomms::ModemDriverException& e)
    {
        goby::glog.is_warn() && goby::glog << group(glog_thread_group_) << "Driver " << mm_index
                                           << " had an exception: " << e.what() << std::endl;
        driver_reset();
    }
}

template <int mm_index> lamss::ICEXTrackerMicroModemThread<mm_index>::~ICEXTrackerMicroModemThread()
{
    if (driver_running())
        driver_->shutdown();
}
