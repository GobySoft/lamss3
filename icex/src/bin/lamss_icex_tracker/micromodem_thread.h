#pragma once

#include "goby/middleware/marshalling/protobuf.h"

#include "goby/acomms/modemdriver/driver_exception.h"
#include "goby/acomms/modemdriver/mm_driver.h"
#include "goby/zeromq/application/multi_thread.h"

namespace lamss
{
struct IndexedModemTransmission
{
    int mm_index;
    goby::acomms::protobuf::ModemTransmission msg;
};

template <int mm_index>
class ICEXTrackerMicroModemThread
    : public goby::middleware::SimpleThread<goby::acomms::protobuf::DriverConfig>
{
  public:
    ICEXTrackerMicroModemThread(const goby::acomms::protobuf::DriverConfig& cfg);
    ~ICEXTrackerMicroModemThread();

  private:
    void loop() override;

  private:
    std::unique_ptr<goby::acomms::MMDriver> driver_;
    std::string glog_thread_group_{"MicroModemThread::" + std::to_string(mm_index)};
};
} // namespace lamss

template <int mm_index>
lamss::ICEXTrackerMicroModemThread<mm_index>::ICEXTrackerMicroModemThread(
    const goby::acomms::protobuf::DriverConfig& cfg)
    : goby::middleware::SimpleThread<goby::acomms::protobuf::DriverConfig>(
          cfg, 10 * boost::units::si::hertz)
{
    goby::glog.add_group(glog_thread_group_, goby::util::Colors::yellow);

    driver_.reset(new goby::acomms::MMDriver);

    driver_->signal_receive.connect([this](
                                        const goby::acomms::protobuf::ModemTransmission& message) {
        this->interthread().template publish<groups::icex_tracker_mm_rx, IndexedModemTransmission>(
            {mm_index, message});
    });

    this->interthread().template subscribe<groups::icex_tracker_mm_tx, IndexedModemTransmission>(
        [this](const IndexedModemTransmission& indexed_message) {
            if (indexed_message.mm_index == mm_index)
            {
                goby::glog.is_debug2() && goby::glog << group(glog_thread_group_) << "Received data to transmit" << std::endl;
                if (driver_)
                    driver_->handle_initiate_transmission(indexed_message.msg);
            }
        });

    driver_->startup(cfg);
}

template <int mm_index> void lamss::ICEXTrackerMicroModemThread<mm_index>::loop()
{
    try
    {
        if (driver_)
            driver_->do_work();
    }
    catch (goby::acomms::ModemDriverException& e)
    {
        goby::glog.is_warn() && goby::glog << "Driver " << mm_index
                                           << " had an exception: " << e.what() << std::endl;
        driver_.reset();
        // TODO failure handling here
    }
}

template <int mm_index> lamss::ICEXTrackerMicroModemThread<mm_index>::~ICEXTrackerMicroModemThread()
{
    if (driver_)
        driver_->shutdown();
}
