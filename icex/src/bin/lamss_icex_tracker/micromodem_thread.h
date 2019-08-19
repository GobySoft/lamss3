#pragma once

#include "goby/middleware/marshalling/protobuf.h"

#include "goby/acomms/modemdriver/mm_driver.h"
#include "goby/acomms/modemdriver/driver_exception.h"
#include "goby/zeromq/application/multi_thread.h"

namespace lamss
{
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
};
} // namespace lamss

template <int mm_index>
lamss::ICEXTrackerMicroModemThread<mm_index>::ICEXTrackerMicroModemThread(
    const goby::acomms::protobuf::DriverConfig& cfg)
    : goby::middleware::SimpleThread<goby::acomms::protobuf::DriverConfig>(
          cfg, 10 * boost::units::si::hertz)
{
    driver_.reset(new goby::acomms::MMDriver);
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
        goby::glog.is_warn() && goby::glog << "Driver " << mm_index << " had an exception: " << e.what() << std::endl;
        driver_.reset();
        // TODO failure handling here
    }
}

template <int mm_index> lamss::ICEXTrackerMicroModemThread<mm_index>::~ICEXTrackerMicroModemThread()
{
    if (driver_)
        driver_->shutdown();
}
