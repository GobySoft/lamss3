#include "goby/middleware/marshalling/protobuf.h"

#include "goby/zeromq/application/multi_thread.h"

#include "config.pb.h"
#include "groups.h"
#include "micromodem_thread.h"
#include "udp_thread.h"

using goby::glog;
using goby::acomms::protobuf::ModemTransmission;

namespace lamss
{
class ICEXTrackerConfigurator
    : public goby::middleware::ProtobufConfigurator<protobuf::ICEXTrackerConfig>
{
  public:
    ICEXTrackerConfigurator(int argc, char* argv[])
        : goby::middleware::ProtobufConfigurator<protobuf::ICEXTrackerConfig>(argc, argv)
    {
        protobuf::ICEXTrackerConfig& cfg = mutable_cfg();

        if (cfg.udp_driver_cfg().driver_type() != goby::acomms::protobuf::DRIVER_UDP)
        {
            std::cerr << "udp_driver_cfg must be of type DRIVER_UDP" << std::endl;
            exit(EXIT_FAILURE);
        }

        if (cfg.mm_driver_cfg_size() < 3 || cfg.mm_driver_cfg_size() > 4)
        {
            std::cerr << "Must define 3 or 4 modems in mm_driver_cfg" << std::endl;
            exit(EXIT_FAILURE);
        }

        for (const auto& mm_driver_cfg : cfg.mm_driver_cfg())
        {
            if (mm_driver_cfg.driver_type() != goby::acomms::protobuf::DRIVER_WHOI_MICROMODEM)
            {
                std::cerr << "mm_driver_cfg must be of type DRIVER_WHOI_MICROMODEM" << std::endl;
                exit(EXIT_FAILURE);
            }
        }

        if (cfg.tx_mm_index() > cfg.mm_driver_cfg_size())
        {
            std::cerr << "tx_mm_index exceeds number of modems defined" << std::endl;
            exit(EXIT_FAILURE);
        }
    }
};

class ICEXTracker : public goby::zeromq::MultiThreadApplication<protobuf::ICEXTrackerConfig>
{
  public:
    ICEXTracker();

  private:
    int current_tx_mm_index_;
};
} // namespace lamss

int main(int argc, char* argv[])
{
    return goby::run<lamss::ICEXTracker>(lamss::ICEXTrackerConfigurator(argc, argv));
}

lamss::ICEXTracker::ICEXTracker() : current_tx_mm_index_(cfg().tx_mm_index())
{
    // forward incoming data from Micro-Modems to the UDP Driver
    interthread().subscribe<groups::icex_tracker_mm_rx, IndexedModemTransmission>(
        [this](const IndexedModemTransmission& indexed_message) {
            goby::glog.is_verbose() &&
                goby::glog << "Received data from Micro-Modem index: " << indexed_message.mm_index << std::endl;
            interthread().publish<groups::icex_tracker_udp_tx>(indexed_message);
        });

    // forward incoming data from the UDP Driver to the appropriate Tx Micro-Modem
    interthread().subscribe<groups::icex_tracker_udp_rx, ModemTransmission>(
        [this](const ModemTransmission& msg) {
            goby::glog.is_verbose() &&
                goby::glog << "Received data from UDP, transmitting from Micro-Modem index: "
                           << current_tx_mm_index_ << std::endl;
            interthread().publish<groups::icex_tracker_mm_tx, IndexedModemTransmission>(
                {current_tx_mm_index_, msg});
        });

    launch_thread<lamss::ICEXTrackerMicroModemThread<0>>(cfg().mm_driver_cfg(0));
    usleep(100000); // for cleanliness of display
    launch_thread<lamss::ICEXTrackerMicroModemThread<1>>(cfg().mm_driver_cfg(1));
    usleep(100000);
    launch_thread<lamss::ICEXTrackerMicroModemThread<2>>(cfg().mm_driver_cfg(2));

    if (cfg().mm_driver_cfg_size() == 4)
    {
        usleep(100000);
        launch_thread<lamss::ICEXTrackerMicroModemThread<3>>(cfg().mm_driver_cfg(3));
    }

    usleep(100000);
    launch_thread<lamss::ICEXTrackerUDPThread>(cfg().udp_driver_cfg());
}
