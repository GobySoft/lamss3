#include "goby/middleware/marshalling/protobuf.h"

#include "goby/middleware/io/udp_point_to_point.h"
#include "goby/zeromq/application/multi_thread.h"

#include "config.pb.h"
#include "groups.h"
#include "micromodem_thread.h"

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
    void data_to_udp(const IndexedModemTransmission& indexed_message);
    void data_to_micromodem(const goby::middleware::protobuf::IOData& io_msg);

  private:
    std::set<int> vehicle_modem_ids_;
    int current_tx_mm_index_;
    std::uint32_t last_udp_frame_start_{0};
};
} // namespace lamss

int main(int argc, char* argv[])
{
    return goby::run<lamss::ICEXTracker>(lamss::ICEXTrackerConfigurator(argc, argv));
}

lamss::ICEXTracker::ICEXTracker() : current_tx_mm_index_(cfg().tx_mm_index())
{
    for (auto id : cfg().vehicle_modem_id()) vehicle_modem_ids_.insert(id);

    // forward incoming data from Micro-Modems to the UDP Driver
    interthread().subscribe<groups::icex_tracker_mm_rx, IndexedModemTransmission>(
        [this](const IndexedModemTransmission& indexed_message) { data_to_udp(indexed_message); });

    // forward incoming data from the UDP Driver to the appropriate Tx Micro-Modem
    interthread().subscribe<groups::icex_tracker_udp_rx, goby::middleware::protobuf::IOData>(
        [this](const goby::middleware::protobuf::IOData& io_msg) { data_to_micromodem(io_msg); });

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
    launch_thread<goby::middleware::io::UDPPointToPointThread<
        groups::icex_tracker_udp_rx, groups::icex_tracker_udp_tx,
        goby::middleware::io::PubSubLayer::INTERTHREAD,
        goby::middleware::io::PubSubLayer::INTERTHREAD>>(cfg().udp());
}

void lamss::ICEXTracker::data_to_udp(const IndexedModemTransmission& indexed_message)
{
    std::string type =
        (indexed_message.msg.type() == ModemTransmission::DRIVER_SPECIFIC)
            ? goby::acomms::micromodem::protobuf::TransmissionType_Name(
                  indexed_message.msg.GetExtension(goby::acomms::micromodem::protobuf::transmission)
                      .type())
            : ModemTransmission::TransmissionType_Name(indexed_message.msg.type());

    goby::glog.is_verbose() && goby::glog << "Received " << type
                                          << " from Micro-Modem index: " << indexed_message.mm_index
                                          << std::endl;

    goby::glog.is_debug2() && goby::glog << "Full msg (from MMDriver): "
                                         << indexed_message.msg.ShortDebugString() << std::endl;

    if (vehicle_modem_ids_.count(indexed_message.msg.dest()))
    {
        goby::glog.is_debug1() && goby::glog << "Not forwarded via UDP as it is not "
                                                "directed to the vehicle(s): (dest id: "
                                             << indexed_message.msg.dest() << ")" << std::endl;
    }
    else
    {
        ModemTransmission msg = indexed_message.msg;

        // rewrite dest (if necessary)
        msg.set_dest(cfg().topside_modem_id());

        // rewrite ack frame numbers
        if (msg.type() == ModemTransmission::ACK)
        {
            for (int i = 0, n = msg.acked_frame_size(); i < n; ++i)
                msg.set_acked_frame(i, msg.acked_frame(i) + last_udp_frame_start_);

            goby::glog.is_debug2() &&
                goby::glog << "Full msg (after rewrite): " << msg.ShortDebugString() << std::endl;
        }

        auto io_msg = std::make_shared<goby::middleware::protobuf::IOData>();
        msg.SerializeToString(io_msg->mutable_data());
        interthread().publish<groups::icex_tracker_udp_tx>(io_msg);
    }
}

void lamss::ICEXTracker::data_to_micromodem(const goby::middleware::protobuf::IOData& io_msg)
{
    goby::glog.is_verbose() &&
        goby::glog << "Received data from UDP, transmitting from Micro-Modem index: "
                   << current_tx_mm_index_ << std::endl;

    ModemTransmission msg;
    msg.ParseFromString(io_msg.data());
    last_udp_frame_start_ = msg.frame_start();
    interthread().publish<groups::icex_tracker_mm_tx, IndexedModemTransmission>(
        {current_tx_mm_index_, msg});
}
