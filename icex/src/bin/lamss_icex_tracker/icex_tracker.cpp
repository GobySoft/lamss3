#include "goby/middleware/marshalling/protobuf.h"

#include "goby/middleware/io/udp_point_to_point.h"
#include "goby/zeromq/application/multi_thread.h"

#include "lamss/lib_goby3_lamss_gateway/groups.h"
#include "lamss/lib_lamss_protobuf/lamss_status.pb.h"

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

        if (cfg.driver_cfg_size() < 3 || cfg.driver_cfg_size() > 4)
        {
            std::cerr << "Must define 3 or 4 modems in driver_cfg" << std::endl;
            exit(EXIT_FAILURE);
        }

        for (const auto& driver_cfg : cfg.driver_cfg())
        {
            if (driver_cfg.driver_type() != goby::acomms::protobuf::DRIVER_WHOI_MICROMODEM &&
                driver_cfg.driver_type() != goby::acomms::protobuf::DRIVER_UDP)
            {
                std::cerr << "driver_cfg must be of type DRIVER_WHOI_MICROMODEM or DRIVER_UDP"
                          << std::endl;
                exit(EXIT_FAILURE);
            }
        }

        if (cfg.tx_mm_index() > cfg.driver_cfg_size())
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

    void record_travel_time(int src_id, int dest_id, goby::time::MicroTime owtt);

  private:
    std::set<int> vehicle_modem_ids_;
    int current_tx_mm_index_;
    std::uint32_t last_udp_frame_start_{0};

    // map of vehicle ID to map of range ID to latest one-way travel times
    std::map<int, std::map<int, goby::time::MicroTime>> latest_travel_times_;

    std::map<int, goby::time::MicroTime> last_tx_time_;

    std::string glog_tracker_group_{"tracker"};
    bool is_micromodem_{true};
};
} // namespace lamss

int main(int argc, char* argv[])
{
    return goby::run<lamss::ICEXTracker>(lamss::ICEXTrackerConfigurator(argc, argv));
}

lamss::ICEXTracker::ICEXTracker() : current_tx_mm_index_(cfg().tx_mm_index())
{
    goby::glog.add_group(glog_tracker_group_, goby::util::Colors::lt_green);

    if (cfg().driver_cfg(0).driver_type() != goby::acomms::protobuf::DRIVER_WHOI_MICROMODEM)
        is_micromodem_ = false;

    for (auto id : cfg().vehicle_modem_id()) vehicle_modem_ids_.insert(id);

    // forward incoming data from Micro-Modems to the UDP Driver
    interthread().subscribe<groups::icex_tracker_mm_rx, IndexedModemTransmission>(
        [this](const IndexedModemTransmission& indexed_message) { data_to_udp(indexed_message); });

    // forward incoming data from the UDP Driver to the appropriate Tx Micro-Modem
    interthread().subscribe<groups::icex_tracker_udp_rx, goby::middleware::protobuf::IOData>(
        [this](const goby::middleware::protobuf::IOData& io_msg) { data_to_micromodem(io_msg); });

    // record expect start of vehicle transmit
    interprocess().subscribe<lamss::groups::acomms_mac_slot_start, ModemTransmission>(
        [this](const ModemTransmission& msg) {
            if (vehicle_modem_ids_.count(msg.src()))
            {
                glog.is_debug1() && glog << group(glog_tracker_group_)
                                         << "Detected start of transmission slot for id: "
                                         << msg.src() << ", clearing travel times map" << std::endl;
                latest_travel_times_.erase(msg.src());

                // actual transmit will occur on next PPS following MAC slot start
                last_tx_time_[msg.src()] =
                    msg.time_with_units() + goby::time::MicroTime(1 * boost::units::si::seconds);
            }
        });

    interprocess()
        .subscribe<lamss::groups::lamss_status_in, LAMSS_STATUS,
                   goby::middleware::MarshallingScheme::PROTOBUF>(
            [this](const LAMSS_STATUS& status) {
                if (vehicle_modem_ids_.count(status.node()) &&
                    latest_travel_times_.count(status.node()))
                {
                    glog.is_debug1() &&
                        glog << group(glog_tracker_group_)
                             << "Received LAMSS_STATUS: " << status.ShortDebugString() << std::endl;
                    latest_travel_times_.erase(status.node());
                }
            });

    launch_thread<lamss::ICEXTrackerMicroModemThread<0>>(cfg().driver_cfg(0));
    usleep(100000); // for cleanliness of display
    launch_thread<lamss::ICEXTrackerMicroModemThread<1>>(cfg().driver_cfg(1));
    usleep(100000);
    launch_thread<lamss::ICEXTrackerMicroModemThread<2>>(cfg().driver_cfg(2));

    if (cfg().driver_cfg_size() == 4)
    {
        usleep(100000);
        launch_thread<lamss::ICEXTrackerMicroModemThread<3>>(cfg().driver_cfg(3));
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

        // rewrite ack frame numbers for Micro-Modem (UDP frame number just passes through)
        if (msg.type() == ModemTransmission::ACK && is_micromodem_)
        {
            for (int i = 0, n = msg.acked_frame_size(); i < n; ++i)
                msg.set_acked_frame(i, msg.acked_frame(i) + last_udp_frame_start_);
        }

        goby::glog.is_debug2() &&
            goby::glog << "Full msg (after rewrite): " << msg.ShortDebugString() << std::endl;

        // record travel time (if applicable)
        if (msg.HasExtension(goby::acomms::micromodem::protobuf::transmission))
        {
            const auto& transmission =
                msg.GetExtension(goby::acomms::micromodem::protobuf::transmission);
            if (transmission.receive_stat_size() > 0 &&
                (transmission.receive_stat(0).clock_mode() ==
                 goby::acomms::micromodem::protobuf::SYNC_TO_PPS_AND_CCCLK_GOOD) &&
                last_tx_time_.count(msg.src()) && transmission.has_ranging_reply() &&
                transmission.ranging_reply().one_way_travel_time_size() > 0)
            {
                auto rx_id = cfg().driver_cfg(indexed_message.mm_index).modem_id();

                record_travel_time(msg.src(), rx_id,
                                   transmission.receive_stat(0).time_with_units() -
                                       last_tx_time_[msg.src()]);
            }

            if (!is_micromodem_ && transmission.has_ranging_reply() &&
                transmission.ranging_reply().one_way_travel_time_size() > 0)
            {
                auto rx_id = cfg().driver_cfg(indexed_message.mm_index).modem_id();
                // UDP netsim directly writes OWTT into this field
                record_travel_time(msg.src(), rx_id,
                                   transmission.ranging_reply()
                                       .one_way_travel_time_with_units<goby::time::MicroTime>(0));
            }
        }

        auto io_msg = std::make_shared<goby::middleware::protobuf::IOData>();
        msg.SerializeToString(io_msg->mutable_data());
        interthread().publish<groups::icex_tracker_udp_tx>(io_msg);
    }
}

void lamss::ICEXTracker::record_travel_time(int src_id, int dest_id, goby::time::MicroTime owtt)
{
    latest_travel_times_[src_id][dest_id] = owtt;
    glog.is_debug1() && glog << group(glog_tracker_group_) << "New OWTT [" << src_id << "->"
                             << dest_id << "]: " << latest_travel_times_[src_id][dest_id].value()
                             << " us" << std::endl;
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
