// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include <iomanip>
#include <numeric>
#include <sstream>

#include "goby/middleware/marshalling/protobuf.h"
#include "goby/util/constants.h"

#include "goby/middleware/io/udp_point_to_point.h"
#include "goby/moos/modem_id_convert.h"
#include "goby/zeromq/application/multi_thread.h"

#include "lamss/core/groups.h"
#include "lamss/core/node_status.pb.h"
#include "lamss/core/status.pb.h"
#include "lamss/core/view_circle.pb.h"
#include "lamss/core/view_seglist.pb.h"
#include "lamss/icex/groups.h"
#include "lamss/icex/icex_tracking.pb.h"
#include "lamss/icex/trilateration.h"
#include "lamss/virtual_ocean/groups.h"
#include "lamss/virtual_ocean/modem_sim.pb.h"

#include <boost/bimap.hpp>
#include <boost/circular_buffer.hpp>
#include <boost/units/io.hpp>

#ifdef LAMSS_ICEX_HAS_GOBY_MAP
#include "goby/middleware/map/groups.h"
#include "goby/middleware/protobuf/map.pb.h"
#endif

#include "config.pb.h"
#include "micromodem_thread.h"

using goby::glog;
using goby::acomms::protobuf::ModemTransmission;

namespace si = boost::units::si;
using boost::units::quantity;

namespace
{
#ifdef LAMSS_ICEX_HAS_GOBY_MAP
const std::string ranges_layer{"ICEX ranges"};
const std::string fixes_layer{"ICEX fixes"};
const std::string range_colour{"#e67e22"};
const std::string fix_colour{"#c0392b"};
// two of the vehicle's 15 s slots, in case a slot start is missed
constexpr double drawing_duration{60};
#endif
} // namespace

namespace lamss
{
class ICEXTrackerConfigurator
    : public goby::middleware::ProtobufConfigurator<lamss::icex::ICEXTrackerConfig>
{
  public:
    ICEXTrackerConfigurator(int argc, char* argv[])
        : goby::middleware::ProtobufConfigurator<lamss::icex::ICEXTrackerConfig>(argc, argv)
    {
        lamss::icex::ICEXTrackerConfig& cfg = mutable_cfg();

        if (cfg.driver_cfg_size() < 4 || cfg.driver_cfg_size() > 5)
        {
            std::cerr << "Must define 4 or 5 modems in driver_cfg" << std::endl;
            exit(EXIT_FAILURE);
        }

        // # beacons is one less than number of modems (less hydrohole)
        if (cfg.beacon_depth_size() != cfg.driver_cfg_size() - 1)
        {
            std::cerr << "Must define a beacon_depth for each defined beacon" << std::endl;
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

        if (cfg.start_modems() && !cfg.has_udp())
        {
            std::cerr << "udp is required when start_modems is true" << std::endl;
            exit(EXIT_FAILURE);
        }
    }
};

class ICEXTracker : public goby::zeromq::MultiThreadApplication<lamss::icex::ICEXTrackerConfig>
{
  public:
    ICEXTracker();

    struct XYZ
    {
        quantity<si::length> x{std::numeric_limits<double>::quiet_NaN() * si::meters};
        quantity<si::length> y{std::numeric_limits<double>::quiet_NaN() * si::meters};
        quantity<si::length> z{std::numeric_limits<double>::quiet_NaN() * si::meters};
    };

    struct XYError
    {
        quantity<si::length> x_stdev{std::numeric_limits<double>::quiet_NaN() * si::meters};
        quantity<si::length> y_stdev{std::numeric_limits<double>::quiet_NaN() * si::meters};
        double xy_corr{std::numeric_limits<double>::quiet_NaN()};
    };

    struct BeaconPosTime
    {
        XYZ pos;
        XYError pos_err;
        quantity<si::time> owtt{std::numeric_limits<double>::quiet_NaN() * si::seconds};
    };

  private:
    void set_tx_rx_config(const lamss::icex::TransmitSelection& selection);

    void data_to_udp(const lamss::core::NamedModemTransmission& indexed_message);
    void data_to_micromodem(const goby::middleware::protobuf::IOData& io_msg);

    void record_travel_time(int src_id, int dest_id, goby::time::MicroTime owtt,
                            goby::time::MicroTime heard);
    void start_slot(int vehicle_id, goby::time::MicroTime slot_start);
    void do_lbl_computation(int vehicle_id, const lamss::core::LAMSS_STATUS& status);
    std::tuple<XYZ, XYError> compute_lbl_position(int vehicle_id,
                                                  std::map<int, BeaconPosTime> beacons,
                                                  XYZ estimated_auv_pos);
    std::string beacon_name_from_modem_id(int beacon_id)
    {
        return beacon_name_from_driver_index(modem_id_to_driver_.left.at(beacon_id));
    }

    void publish_range(int vehicle_id, int beacon_id, double x, double y, double range, double owtt,
                       bool from_group_velocity);
    std::string tagged(const std::string& name)
    {
        return cfg().has_drawing_tag() ? name + "_" + cfg().drawing_tag() : name;
    }
#ifdef LAMSS_ICEX_HAS_GOBY_MAP
    std::string tagged_layer(const std::string& layer)
    {
        return cfg().has_drawing_tag() ? layer + " (" + cfg().drawing_tag() + ")" : layer;
    }
#endif
    void clear_drawings(int vehicle_id);
    // the vehicle's node name, as Liaison's map knows it, when the modem ID lookup has it
    std::string vehicle_name(int vehicle_id)
    {
        std::string name = modem_lookup_.get_name_from_id(vehicle_id);
        return name == std::to_string(vehicle_id) ? "veh" + name : name;
    }

    void
    publish_error_ellipse(int vehicle_id, int num_beacons,
                          std::tuple<lamss::ICEXTracker::XYZ, lamss::ICEXTracker::XYError> result);

  private:
    std::set<int> vehicle_modem_ids_;
    int current_tx_mm_index_;
    std::set<int> omit_range_index_;
    //    std::uint32_t last_udp_frame_start_{0};

    struct TravelTime
    {
        goby::time::MicroTime owtt;
        // the reception's time on the MAC's clock, which a replay leaves as recorded
        goby::time::MicroTime heard;
    };
    // map of vehicle ID to map of range ID to latest one-way travel times
    std::map<int, std::map<int, TravelTime>> latest_travel_times_;

    // map of vehicle ID to number of beacons used in last calculation
    std::map<int, int> last_beacon_count_;
    // map of vehicle ID to the latest reception used in last calculation
    std::map<int, goby::time::MicroTime> last_result_heard_;

    // map of vehicle ID to its expected last transmit time
    std::map<int, goby::time::MicroTime> last_tx_time_;

    // map modem id (15,10,11,12,13) to driver index (0,1,2,3,4) (left) and vice-versa (right)
    boost::bimap<int, int> modem_id_to_driver_;

    // map of modem id to last node report
    std::map<int, lamss::core::LegacyNodeReport> beacon_node_reports_;

    boost::circular_buffer<lamss::core::LegacyNodeReport> camp_node_reports_;

    std::string glog_tracker_group_{"tracker"};
    bool is_micromodem_{true};

    static constexpr int min_beacon_count{2};
    static constexpr int max_beacon_count{5};

    // map vehicle name to modem id
    goby::moos::ModemIdConvert modem_lookup_;
    // map modem id pair to group velocity
    std::map<int, std::map<int, quantity<boost::units::si::velocity>>> group_velocities_;
    std::map<int, std::map<int, quantity<boost::units::si::velocity>>> group_velocities_stdev_;

    quantity<boost::units::si::velocity> drift_speed_{0 * boost::units::si::meters_per_second};
    quantity<boost::units::degree::plane_angle> drift_heading_{0 * boost::units::degree::degrees};

    lamss::icex::TransmitSelection current_selection_;
};

inline std::ostream& operator<<(std::ostream& os, const ICEXTracker::XYZ& xyz)
{
    return (os << "x: " << xyz.x << ", y: " << xyz.y << ", z: " << xyz.z);
}

inline std::ostream& operator<<(std::ostream& os, const ICEXTracker::XYError& xy_err)
{
    return (os << "std x: " << xy_err.x_stdev << ", std y: " << xy_err.y_stdev
               << ", corr xy: " << xy_err.xy_corr);
}

inline std::ostream& operator<<(std::ostream& os, const ICEXTracker::BeaconPosTime& beacon)
{
    return (os << "pos: [" << beacon.pos << "], error: [" << beacon.pos_err << "], "
               << "owtt: " << beacon.owtt);
}

} // namespace lamss

int main(int argc, char* argv[])
{
    return goby::run<lamss::ICEXTracker>(lamss::ICEXTrackerConfigurator(argc, argv));
}

lamss::ICEXTracker::ICEXTracker()
    : current_tx_mm_index_(cfg().initial_tx_rx().beacon()),
      camp_node_reports_(cfg().camp_history_elements())
{
    goby::glog.add_group(glog_tracker_group_, goby::util::Colors::lt_green);

    is_micromodem_ =
        (cfg().driver_cfg(0).driver_type() == goby::acomms::protobuf::DRIVER_WHOI_MICROMODEM);

    for (auto id : cfg().vehicle_modem_id()) vehicle_modem_ids_.insert(id);

    for (int i = 0, n = cfg().driver_cfg_size(); i < n; ++i)
        modem_id_to_driver_.left.insert(std::make_pair(cfg().driver_cfg(i).modem_id(), i));

    for (auto omit : cfg().omit_range_index()) omit_range_index_.insert(omit);

    if (cfg().has_modem_id_lookup_path())
    {
        std::string id_lookup_output = modem_lookup_.read_lookup_file(cfg().modem_id_lookup_path());
        glog.is_debug1() && glog << id_lookup_output << std::flush;
    }

    auto receive = [this](const lamss::core::NamedModemTransmission& indexed_message)
    { data_to_udp(indexed_message); };
    if (cfg().start_modems())
    {
        // forward incoming data from Micro-Modems to the UDP Driver
        interthread()
            .subscribe<lamss::icex::groups::icex_tracker_mm_rx,
                       lamss::core::NamedModemTransmission>(receive);

        // forward incoming data from the UDP Driver to the appropriate Tx Micro-Modem
        interthread()
            .subscribe<lamss::icex::groups::icex_tracker_udp_rx,
                       goby::middleware::protobuf::IOData>(
                [this](const goby::middleware::protobuf::IOData& io_msg)
                { data_to_micromodem(io_msg); });
    }
    else
    {
        interprocess()
            .subscribe<lamss::icex::groups::icex_tracker_mm_rx,
                       lamss::core::NamedModemTransmission>(receive);
    }

    // record expect start of vehicle transmit
    interprocess().subscribe<lamss::core::groups::acomms_mac_slot_start, ModemTransmission>(
        [this](const ModemTransmission& msg)
        {
            if (vehicle_modem_ids_.count(msg.src()))
            {
                glog.is_debug1() && glog << group(glog_tracker_group_)
                                         << "Detected start of transmission slot for id: "
                                         << msg.src() << ", clearing travel times map" << std::endl;

                start_slot(msg.src(), msg.time_with_units<goby::time::MicroTime>());

                // actual transmit will occur on next PPS following MAC slot start
                last_tx_time_[msg.src()] =
                    msg.time_with_units() + goby::time::MicroTime(1 * boost::units::si::seconds);
            }
        });

    interprocess()
        .subscribe<lamss::core::groups::lamss_status_in, lamss::core::LAMSS_STATUS,
                   goby::middleware::MarshallingScheme::PROTOBUF>(
            [this](const lamss::core::LAMSS_STATUS& status)
            {
                if (vehicle_modem_ids_.count(status.node()) &&
                    latest_travel_times_.count(status.node()))
                {
                    glog.is_debug3() && glog << group(glog_tracker_group_)
                                             << "Received lamss::core::LAMSS_STATUS: "
                                             << status.ShortDebugString() << std::endl;

                    do_lbl_computation(status.node(), status);
                }
            });

    interprocess()
        .subscribe<lamss::core::groups::node_report, lamss::core::LegacyNodeReport,
                   goby::middleware::MarshallingScheme::PROTOBUF>(
            [this](const lamss::core::LegacyNodeReport& nr)
            {
                // such as the camp's own LAMSS_STATUS, looped back by pAcommsHandler with no nav
                if (!std::isfinite(nr.x()) || !std::isfinite(nr.y()))
                    return;

                for (int i = 0; i < max_beacon_count; ++i)
                {
                    if (nr.name() == beacon_name_from_driver_index(i))
                    {
                        beacon_node_reports_[modem_id_to_driver_.right.at(i)] = nr;
                        return;
                    }
                }

                if (nr.name() == cfg().camp_name())
                {
                    drift_speed_ = nr.spd() * boost::units::si::meters_per_second;
                    drift_heading_ = nr.hdg() * boost::units::degree::degrees;
                    camp_node_reports_.push_back(nr);

                    // provide a node report for the hydrohole
                    lamss::core::LegacyNodeReport hydrohole_nr;
                    hydrohole_nr.set_name(tagged("hydrohole"));
                    hydrohole_nr.set_type("icehole");
                    hydrohole_nr.set_x_with_units(nr.x_with_units() +
                                                  cfg().hydrohole_dx_with_units());
                    hydrohole_nr.set_y_with_units(nr.y_with_units() +
                                                  cfg().hydrohole_dy_with_units());

                    auto hydrohole_time = nr.time_with_units();

                    hydrohole_nr.set_time_with_units(hydrohole_time);
                    hydrohole_nr.set_utc_time_with_units(hydrohole_time);

                    hydrohole_nr.set_spd_with_units(drift_speed_);
                    hydrohole_nr.set_hdg_with_units(drift_heading_);
                    hydrohole_nr.set_depth_with_units(cfg().hydrohole_depth_with_units());
                    auto hh_latlon = this->geodesy().convert(
                        {hydrohole_nr.x_with_units(), hydrohole_nr.y_with_units()});
                    hydrohole_nr.set_lat_with_units(hh_latlon.lat);
                    hydrohole_nr.set_lon_with_units(hh_latlon.lon);
                    interprocess().publish<lamss::core::groups::node_report_out>(hydrohole_nr);

                    return;
                }
            });

    interprocess()
        .subscribe<lamss::icex::groups::icex_selection_request, lamss::icex::TransmitSelection>(
            [this](const lamss::icex::TransmitSelection& selection)
            { set_tx_rx_config(selection); });

    interprocess()
        .subscribe<lamss::virtual_ocean::groups::transmission_grp_vel,
                   lamss::virtual_ocean::TransmitGroupVelocity>(
            [this](const lamss::virtual_ocean::TransmitGroupVelocity& msg)
            {
                glog.is_debug3() && glog << "Received group velocity update: "
                                         << msg.ShortDebugString() << std::endl;
                int id1 = modem_lookup_.get_id_from_name(msg.source());
                int id2 = modem_lookup_.get_id_from_name(msg.receiver());

                if (std::isnan(msg.group_velocity()) || std::isnan(msg.group_velocity_std()))
                {
                    glog.is_warn() && glog << "Received NaN update for group velocity (not using): "
                                           << msg.ShortDebugString() << std::endl;
                    return;
                }
                else if (msg.group_velocity() < cfg().min_group_velocity() ||
                         msg.group_velocity() > cfg().max_group_velocity())
                {
                    glog.is_warn() &&
                        glog << "Received out-of-range update for group velocity (not using): "
                             << msg.ShortDebugString() << std::endl;
                    return;
                }

                group_velocities_[id1][id2] =
                    msg.group_velocity() * boost::units::si::meters_per_second;
                group_velocities_stdev_[id1][id2] =
                    msg.group_velocity_std() * boost::units::si::meters_per_second;
                // reciprocal
                group_velocities_[id2][id1] =
                    msg.group_velocity() * boost::units::si::meters_per_second;
                group_velocities_stdev_[id2][id1] =
                    msg.group_velocity_std() * boost::units::si::meters_per_second;

                glog.is_debug3() && glog << "Updated table for " << id1 << "-" << id2
                                         << ", group vel: " << msg.group_velocity()
                                         << ", group vel stdev: " << msg.group_velocity_std()
                                         << std::endl;
            });

    if (cfg().start_modems())
    {
        int driver_index = 0;
        launch_thread<lamss::ICEXTrackerMicroModemThread<0>>(cfg().driver_cfg(driver_index++));
        usleep(100000); // for cleanliness of display
        launch_thread<lamss::ICEXTrackerMicroModemThread<1>>(cfg().driver_cfg(driver_index++));
        usleep(100000);
        launch_thread<lamss::ICEXTrackerMicroModemThread<2>>(cfg().driver_cfg(driver_index++));
        usleep(100000);
        launch_thread<lamss::ICEXTrackerMicroModemThread<3>>(cfg().driver_cfg(driver_index++));

        if (cfg().driver_cfg_size() == max_beacon_count)
        {
            usleep(100000);
            launch_thread<lamss::ICEXTrackerMicroModemThread<4>>(cfg().driver_cfg(driver_index++));
        }

        usleep(100000);
        launch_thread<goby::middleware::io::UDPPointToPointThread<
            lamss::icex::groups::icex_tracker_udp_rx, lamss::icex::groups::icex_tracker_udp_tx,
            goby::middleware::io::PubSubLayer::INTERTHREAD,
            goby::middleware::io::PubSubLayer::INTERTHREAD>>(cfg().udp());
    }

    set_tx_rx_config(cfg().initial_tx_rx());
}

void lamss::ICEXTracker::set_tx_rx_config(const lamss::icex::TransmitSelection& selection)
{
    lamss::icex::TransmitChangeNotification change_notification;

    switch (selection.mode())
    {
        case lamss::icex::TRANSMIT_SELECTION_AUTOMATIC:
            if (!(selection.has_beacon() &&
                  selection
                      .has_rx_layer())) // don't process automatic enable message without beacon/rx_layer
                break;

            change_notification.set_metric(selection.metric());

            // otherwise treat same as manual
            [[fallthrough]];
        case lamss::icex::TRANSMIT_SELECTION_MANUAL:
            if (modem_id_to_driver_.right.count(selection.beacon()))
            {
                current_tx_mm_index_ = selection.beacon();
                change_notification.set_mode(selection.mode());
                change_notification.set_beacon(
                    static_cast<lamss::icex::TransmitBeacon>(current_tx_mm_index_));

                goby::acomms::protobuf::DriverConfig driver_cfg;
                auto& mm_cfg =
                    *driver_cfg.MutableExtension(goby::acomms::micromodem::protobuf::config);

                auto& hydrohole_rx_depth = *change_notification.add_receive();
                hydrohole_rx_depth.set_beacon(lamss::icex::RECEIVE_HYDROHOLE);
                hydrohole_rx_depth.set_depth_with_units(cfg().hydrohole_depth_with_units());

                switch (selection.rx_layer())
                {
                    case lamss::icex::RECEIVE_SHALLOW:
                        // RX1 and RX2 will be 100m
                        // RX3 and RX4 will be at 30m

                        // RX3 detector
                        mm_cfg.add_nvram_cfg("detector2.channel_mask,8");
                        // RX3 and RX4 receive
                        mm_cfg.add_nvram_cfg("recv.p2b_chmask,24");

                        for (int i = 0, n = cfg().beacon_depth_size(); i < n; ++i)
                        {
                            auto& rx_depth = *change_notification.add_receive();
                            rx_depth.set_beacon(static_cast<lamss::icex::ReceiveBeacon>(i + 1));
                            rx_depth.set_depth_with_units(
                                cfg().beacon_depth(i).receive_shallow_with_units());
                        }

                        break;

                    case lamss::icex::RECEIVE_DEEP:
                        // RX1 detector
                        mm_cfg.add_nvram_cfg("detector2.channel_mask,2");
                        // RX1 and RX2 receive
                        mm_cfg.add_nvram_cfg("recv.p2b_chmask,6");

                        for (int i = 0, n = cfg().beacon_depth_size(); i < n; ++i)
                        {
                            auto& rx_depth = *change_notification.add_receive();
                            rx_depth.set_beacon(static_cast<lamss::icex::ReceiveBeacon>(i + 1));
                            rx_depth.set_depth_with_units(
                                cfg().beacon_depth(i).receive_deep_with_units());
                        }

                        break;

                    case lamss::icex::RECEIVE_ALL_ARRAY:
                        // TX detector
                        mm_cfg.add_nvram_cfg("detector2.channel_mask,1");
                        // all RX
                        mm_cfg.add_nvram_cfg("recv.p2b_chmask,30");

                        for (int i = 0, n = cfg().beacon_depth_size(); i < n; ++i)
                        {
                            auto& rx_depth = *change_notification.add_receive();
                            rx_depth.set_beacon(static_cast<lamss::icex::ReceiveBeacon>(i + 1));
                            // average
                            rx_depth.set_depth_with_units(
                                (cfg().beacon_depth(i).receive_shallow_with_units() +
                                 cfg().beacon_depth(i).receive_deep_with_units()) /
                                2.0);
                        }

                        break;

                    case lamss::icex::RECEIVE_MAIN_CHANNEL:
                        // TX detector
                        mm_cfg.add_nvram_cfg("detector2.channel_mask,1");
                        // all RX
                        mm_cfg.add_nvram_cfg("recv.p2b_chmask,1");

                        for (int i = 0, n = cfg().beacon_depth_size(); i < n; ++i)
                        {
                            auto& rx_depth = *change_notification.add_receive();
                            rx_depth.set_beacon(static_cast<lamss::icex::ReceiveBeacon>(i + 1));
                            // rx modem is tx modem
                            rx_depth.set_depth_with_units(
                                cfg().beacon_depth(i).transmit_with_units());
                        }

                        break;
                }

                if (!cfg().bypass_setting_receive_mask())
                    interthread().publish<lamss::icex::groups::icex_tracker_mm_cfg>(driver_cfg);

                change_notification.set_rx_layer(selection.rx_layer());

                if (current_tx_mm_index_ == lamss::hydrohole_index)
                    change_notification.set_transmit_depth_with_units(
                        cfg().hydrohole_depth_with_units());
                else
                    change_notification.set_transmit_depth_with_units(
                        cfg().beacon_depth(current_tx_mm_index_ - 1).transmit_with_units());

                current_selection_ = selection;

                interprocess().publish<lamss::icex::groups::icex_transmit_change_notification>(
                    change_notification);
            }
            else
            {
                glog.is_warn() && glog << "Received manual selection for modem index not in use: "
                                       << selection.beacon() << std::endl;
            }

            break;
    }
}

void lamss::ICEXTracker::data_to_udp(const lamss::core::NamedModemTransmission& indexed_message)
{
    std::string type = (indexed_message.msg().type() == ModemTransmission::DRIVER_SPECIFIC)
                           ? goby::acomms::micromodem::protobuf::TransmissionType_Name(
                                 indexed_message.msg()
                                     .GetExtension(goby::acomms::micromodem::protobuf::transmission)
                                     .type())
                           : ModemTransmission::TransmissionType_Name(indexed_message.msg().type());

    goby::glog.is_verbose() && goby::glog << "Received " << type
                                          << " from Micro-Modem index: " << indexed_message.index()
                                          << std::endl;

    goby::glog.is_debug2() && goby::glog << "Full msg (from MMDriver): "
                                         << indexed_message.msg().ShortDebugString() << std::endl;

    if (vehicle_modem_ids_.count(indexed_message.msg().dest()))
    {
        goby::glog.is_debug1() && goby::glog << "Not forwarded via UDP as it is not "
                                                "directed to the vehicle(s): (dest id: "
                                             << indexed_message.msg().dest() << ")" << std::endl;
    }
    else
    {
        ModemTransmission msg = indexed_message.msg();

        // rewrite dest (if necessary)
        msg.set_dest(cfg().topside_modem_id());

        // rewrite ack frame numbers for Micro-Modem (UDP frame number just passes through)
        // if (msg.type() == ModemTransmission::ACK && is_micromodem_)
        // {
        //     for (int i = 0, n = msg.acked_frame_size(); i < n; ++i)
        //         msg.set_acked_frame(i, msg.acked_frame(i) + last_udp_frame_start_);
        // }

        goby::glog.is_debug2() &&
            goby::glog << "Full msg (after rewrite): " << msg.ShortDebugString() << std::endl;

        if (!omit_range_index_.count(indexed_message.index()))
        {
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
                    auto rx_id = modem_id_to_driver_.right.at(indexed_message.index());

                    record_travel_time(msg.src(), rx_id,
                                       transmission.receive_stat(0).time_with_units() -
                                           last_tx_time_[msg.src()],
                                       transmission.receive_stat(0).time_with_units());
                }

                if (!is_micromodem_ && transmission.has_ranging_reply() &&
                    transmission.ranging_reply().one_way_travel_time_size() > 0)
                {
                    auto rx_id = modem_id_to_driver_.right.at(indexed_message.index());

                    // UDP netsim directly writes OWTT into this field
                    record_travel_time(
                        msg.src(), rx_id,
                        transmission.ranging_reply()
                            .one_way_travel_time_with_units<goby::time::MicroTime>(0),
                        msg.time_with_units<goby::time::MicroTime>());
                }
            }
        }

        if (cfg().start_modems())
        {
            auto io_msg = std::make_shared<goby::middleware::protobuf::IOData>();
            msg.SerializeToString(io_msg->mutable_data());
            interthread().publish<lamss::icex::groups::icex_tracker_udp_tx>(io_msg);
        }
    }
}

void lamss::ICEXTracker::record_travel_time(int src_id, int dest_id, goby::time::MicroTime owtt,
                                            goby::time::MicroTime heard)
{
    latest_travel_times_[src_id][dest_id] = {owtt, heard};
    glog.is_debug1() && glog << group(glog_tracker_group_) << "New OWTT [" << src_id << "->"
                             << dest_id << "]: " << owtt.value() << " us" << std::endl;
}

void lamss::ICEXTracker::start_slot(int vehicle_id, goby::time::MicroTime slot_start)
{
    // the slot's own receptions can be handled before its start notice arrives
    auto& owtts = latest_travel_times_[vehicle_id];
    for (auto it = owtts.begin(); it != owtts.end();)
        it = it->second.heard < slot_start ? owtts.erase(it) : std::next(it);
    if (owtts.empty())
        latest_travel_times_.erase(vehicle_id);

    if (!last_result_heard_.count(vehicle_id) || last_result_heard_[vehicle_id] < slot_start)
    {
        last_beacon_count_.erase(vehicle_id);
        last_result_heard_.erase(vehicle_id);
        clear_drawings(vehicle_id);
    }
}

void lamss::ICEXTracker::data_to_micromodem(const goby::middleware::protobuf::IOData& io_msg)
{
    goby::glog.is_verbose() &&
        goby::glog << "Received data from UDP, transmitting from Micro-Modem index: "
                   << current_tx_mm_index_ << std::endl;

    lamss::core::NamedModemTransmission named_tx;
    ModemTransmission& msg = *named_tx.mutable_msg();
    msg.ParseFromString(io_msg.data());
    //    last_udp_frame_start_ = msg.frame_start();

    named_tx.set_index(current_tx_mm_index_);
    named_tx.set_name(beacon_name_from_driver_index(named_tx.index()));

    interprocess()
        .publish<lamss::icex::groups::icex_tracker_mm_tx, lamss::core::NamedModemTransmission>(
            named_tx);
}

void lamss::ICEXTracker::do_lbl_computation(int vehicle_id, const lamss::core::LAMSS_STATUS& status)
{
    // gather beacon information
    const auto& owtts = latest_travel_times_[vehicle_id];

    std::map<int, BeaconPosTime> beacons;
    for (const auto& id_time_p : owtts)
    {
        int beacon_id = id_time_p.first;
        goby::time::MicroTime owtt = id_time_p.second.owtt;

        if (!beacon_node_reports_.count(beacon_id))
        {
            glog.is_warn() && glog << group(glog_tracker_group_)
                                   << "Non-existent node report for beacon id: " << beacon_id
                                   << ". Skipping beacon. " << std::endl;
            continue;
        }

        const auto& nr = beacon_node_reports_[beacon_id];
        auto now = goby::time::SystemClock::now<goby::time::SITime>();
        decltype(now) expire_time(cfg().beacon_position_expire_with_units());
        decltype(now) nr_time(nr.utc_time_with_units());

        // make sure we have a valid node report for this id
        if (nr_time + expire_time < now)
        {
            glog.is_warn() && glog << group(glog_tracker_group_)
                                   << "Stale node report for beacon id: " << beacon_id << "."
                                   << nr.ShortDebugString() << ". Skipping beacon." << std::endl;
            continue;
        }

        beacons.emplace(std::make_pair(
            beacon_id,
            BeaconPosTime{{quantity<si::length>(nr.x_with_units()),
                           quantity<si::length>(nr.y_with_units()),
                           quantity<si::length>(-nr.depth_with_units())},
                          {/* to do fill in GPS errors */},
                          decltype(BeaconPosTime::owtt)(owtt) +
                              decltype(BeaconPosTime::owtt)(cfg().owtt_offset_with_units())}));

        // lamss::core::ViewCircle circle;
        // circle.set_label(beacon_name_from_modem_id(beacon_id) + "_veh" +
        //                  std::to_string(vehicle_id));
        // circle.set_center_x_with_units(nr.x_with_units());
        // circle.set_center_y_with_units(nr.y_with_units());
        // circle.set_radius_with_units(owtt * cfg().avg_sound_speed_with_units());
        // interprocess().publish<lamss::core::groups::view_geometry>(circle);
    }

    bool perform_calculation = true;
    if (beacons.size() < min_beacon_count)
    {
        glog.is_warn() &&
            glog << group(glog_tracker_group_) << "Must have at least " << min_beacon_count
                 << " travel times to compute LBL solution. Not performing computation."
                 << std::endl;
        perform_calculation = false;
    }
    else if (beacons.size() > max_beacon_count)
    {
        glog.is_warn() &&
            glog << group(glog_tracker_group_) << "Received more than the expected maximum of "
                 << max_beacon_count
                 << " travel times to compute LBL solution. Not performing computation."
                 << std::endl;
        perform_calculation = false;
    }
    auto status_xy = geodesy().convert({status.nav_lat_with_units(), status.nav_long_with_units()});
    quantity<si::length> est_nav_x(status_xy.x);
    quantity<si::length> est_nav_y(status_xy.y);
    quantity<si::length> est_nav_z(-status.depth_with_units());
    XYZ estimated_auv_pos({est_nav_x, est_nav_y, est_nav_z});

    // check if we already computed this result for this number of beacons
    if (last_beacon_count_.count(vehicle_id) == 0 ||
        static_cast<int>(beacons.size()) > last_beacon_count_[vehicle_id])
    {
        std::tuple<lamss::ICEXTracker::XYZ, lamss::ICEXTracker::XYError> result;

        // even if we don't perform the calculation, we want to report the DCCL message (for the camp position)
        if (perform_calculation)
            result = compute_lbl_position(vehicle_id, beacons, estimated_auv_pos);

        last_beacon_count_[vehicle_id] = beacons.size();
        auto& heard = last_result_heard_[vehicle_id];
        heard = owtts.begin()->second.heard;
        for (const auto& id_time_p : owtts) heard = std::max(heard, id_time_p.second.heard);

        auto& auv_pos = std::get<0>(result);
        auto& auv_pos_error = std::get<1>(result);

        glog.is_debug1() && glog << group(glog_tracker_group_) << "Result: " << auv_pos
                                 << ", error: " << auv_pos_error << std::endl;

        publish_error_ellipse(vehicle_id, beacons.size(), result);

        lamss::icex::TrackingResult dccl_result;
        dccl_result.set_vehicle_tx_time_with_units(status.timestamp_with_units());
        dccl_result.set_dest(vehicle_id);
        auto& vehicle_correction = *dccl_result.mutable_vehicle_pos();

        auto dx = auv_pos.x - est_nav_x, dy = auv_pos.y - est_nav_y;

        // leave fields unset if they are NaN, as the default is NaN in the .proto message
        if (!std::isnan(dx.value()))
            vehicle_correction.set_dx_with_units(dx);
        if (!std::isnan(dy.value()))
            vehicle_correction.set_dy_with_units(dy);
        if (!std::isnan(auv_pos_error.x_stdev.value()))
            vehicle_correction.set_x_stdev_with_units(auv_pos_error.x_stdev);
        if (!std::isnan(auv_pos_error.y_stdev.value()))
            vehicle_correction.set_y_stdev_with_units(auv_pos_error.y_stdev);
        if (!std::isnan(auv_pos_error.xy_corr))
            vehicle_correction.set_corr_xy_with_units(auv_pos_error.xy_corr);

        if (camp_node_reports_.size() >= 1)
        {
            dccl_result.mutable_hydrohole_pos()->set_x_with_units(
                camp_node_reports_.back().x_with_units() + cfg().hydrohole_dx_with_units());
            dccl_result.mutable_hydrohole_pos()->set_y_with_units(
                camp_node_reports_.back().y_with_units() + cfg().hydrohole_dy_with_units());
        }
        else
        {
            glog.is_warn() && glog << group(glog_tracker_group_)
                                   << "No valid camp node reports available, setting "
                                      "hydrohole position to 0,0"
                                   << std::endl;

            dccl_result.mutable_hydrohole_pos()->set_x(0);
            dccl_result.mutable_hydrohole_pos()->set_y(0);
        }

        dccl_result.mutable_hydrohole_drift()->set_heading_with_units(drift_heading_);
        dccl_result.mutable_hydrohole_drift()->set_speed_with_units(drift_speed_);

        for (const auto& beacon_p : beacon_node_reports_)
        {
            // don't include the 25kHz hydrohole modem
            if (beacon_p.first == modem_id_to_driver_.right.at(lamss::hydrohole_index))
                continue;

            auto& xyz_modem_pos = *dccl_result.add_modem_pos();

            auto dx = quantity<si::length>(beacon_p.second.x_with_units()) -
                      quantity<si::length>(dccl_result.hydrohole_pos().x_with_units());
            auto dy = quantity<si::length>(beacon_p.second.y_with_units()) -
                      quantity<si::length>(dccl_result.hydrohole_pos().y_with_units());
            xyz_modem_pos.set_dx_with_units(dx);
            xyz_modem_pos.set_dy_with_units(dy);
        }

        dccl_result.set_rx_layer(current_selection_.rx_layer());

        glog.is_debug1() && glog << group(glog_tracker_group_)
                                 << "DCCL Result: " << dccl_result.ShortDebugString() << std::endl;

        if (beacons.size() == 1 ||
            (dccl_result.vehicle_pos().has_dx() && dccl_result.vehicle_pos().has_dy()))
        {
            // publish to pAcommsHandler
            interprocess()
                .publish<lamss::core::groups::pAcommsHandler_multiplex, lamss::icex::TrackingResult,
                         goby::middleware::MarshallingScheme::PROTOBUF>(dccl_result);
        }
        else
        {
            glog.is_warn() &&
                glog << group(glog_tracker_group_)
                     << "Not publishing DCCL result because the trilateration returned no dx, dy"
                     << std::endl;
        }

        // provide a node report for the track solution
        lamss::core::LegacyNodeReport track_nr;
        track_nr.set_name(tagged("veh" + std::to_string(vehicle_id) + "_track_" +
                                 std::to_string(beacons.size()) + "bcn"));
        track_nr.set_type("auv");
        track_nr.set_x_with_units(auv_pos.x);
        track_nr.set_y_with_units(auv_pos.y);
        track_nr.set_time_with_units(status.timestamp_with_units());
        track_nr.set_utc_time_with_units(status.timestamp_with_units());
        track_nr.set_spd(0);
        track_nr.set_hdg(0);
        track_nr.set_depth(0);
        auto latlon = this->geodesy().convert({auv_pos.x, auv_pos.y});
        track_nr.set_lat_with_units(latlon.lat);
        track_nr.set_lon_with_units(latlon.lon);
        interprocess().publish<lamss::core::groups::node_report_out>(track_nr);
    }
    else
    {
        glog.is_debug2() && glog << group(glog_tracker_group_) << "Not recalculating result for "
                                 << beacons.size() << " beacons" << std::endl;
    }
}

std::tuple<lamss::ICEXTracker::XYZ, lamss::ICEXTracker::XYError>
lamss::ICEXTracker::compute_lbl_position(int vehicle_id, std::map<int, BeaconPosTime> beacons,
                                         XYZ estimated_auv_pos)
{
    glog.is_debug1() && glog << group(glog_tracker_group_) << "Computing LBL position with "
                             << beacons.size() << " beacons:" << std::endl;
    for (const auto& beacon_p : beacons)
        glog.is_debug1() && glog << group(glog_tracker_group_) << "\t" << beacon_p.first << ": "
                                 << beacon_p.second << std::endl;

    glog.is_debug1() && glog << group(glog_tracker_group_)
                             << "\tinitial estimated auv position: " << estimated_auv_pos
                             << std::endl;

    std::vector<lamss::icex::RangeCircle> circles;
    for (const auto& beacon_p : beacons)
    {
        int beacon_id = beacon_p.first;
        const BeaconPosTime& beacon_details = beacon_p.second;

        double temp_range = 0;
        // using uSimModemRange values
        bool from_group_velocity =
            group_velocities_.count(vehicle_id) && group_velocities_[vehicle_id].count(beacon_id);
        if (from_group_velocity)
        {
            glog.is_debug2() &&
                glog << group(glog_tracker_group_)
                     << "Using group velocity: " << group_velocities_[vehicle_id][beacon_id]
                     << ", and stdev: " << group_velocities_stdev_[vehicle_id][beacon_id] << " for "
                     << vehicle_id << "->" << beacon_id << std::endl;
            temp_range =
                (beacon_details.owtt * group_velocities_[vehicle_id][beacon_id]) / si::meters;
        }
        else
        {
            glog.is_warn() && glog << group(glog_tracker_group_) << "No group velocity value for "
                                   << vehicle_id << "->" << beacon_id
                                   << ", using default of: " << cfg().avg_sound_speed()
                                   << std::endl;
            temp_range = beacon_details.owtt / si::seconds * cfg().avg_sound_speed();
        }
        publish_range(vehicle_id, beacon_id, beacon_details.pos.x / si::meters,
                      beacon_details.pos.y / si::meters, temp_range,
                      beacon_details.owtt / si::seconds, from_group_velocity);
        circles.push_back(
            {beacon_details.pos.x / si::meters, beacon_details.pos.y / si::meters, temp_range});
    }

    XYZ auv_pos;
    XYError auv_pos_error;
    auto fix = lamss::icex::trilaterate(circles, estimated_auv_pos.x / si::meters,
                                        estimated_auv_pos.y / si::meters, cfg().two_modem_stdev());
    if (!fix)
    {
        glog.is_warn() && glog << group(glog_tracker_group_) << "No trilateration solution"
                               << std::endl;
        return std::make_tuple(auv_pos, auv_pos_error);
    }

    double stdev = fix->stdev;
    if (stdev < cfg().min_lbl_stdev())
    {
        glog.is_debug1() && glog << group(glog_tracker_group_) << "LBL pos stdev: " << stdev
                                 << ". Pre-config min stdev of " << cfg().min_lbl_stdev()
                                 << " is used." << std::endl;
        stdev = cfg().min_lbl_stdev();
    }

    auv_pos.x = fix->x * si::meters;
    auv_pos.y = fix->y * si::meters;
    auv_pos_error.x_stdev = stdev * si::meters;
    auv_pos_error.y_stdev = stdev * si::meters;
    auv_pos_error.xy_corr = 0;
    return std::make_tuple(auv_pos, auv_pos_error);
}

// publish error ellipse as MOOS-IvP XYPolygon
void lamss::ICEXTracker::publish_error_ellipse(
    int vehicle_id, int num_beacons,
    std::tuple<lamss::ICEXTracker::XYZ, lamss::ICEXTracker::XYError> result)
{
    auto& auv_pos = std::get<0>(result);
    auto& auv_pos_error = std::get<1>(result);

    double x_stdev = auv_pos_error.x_stdev / si::meters;
    double y_stdev = auv_pos_error.y_stdev / si::meters;
    double cov_xy = auv_pos_error.xy_corr * x_stdev * y_stdev;

    auto ellipse = lamss::icex::error_ellipse(x_stdev * x_stdev, y_stdev * y_stdev, cov_xy);
    double major_axis = ellipse.major_axis;
    double minor_axis = ellipse.minor_axis;
    double rot_angle = ellipse.rotation;

    auto pi = goby::util::pi<double>;
    glog.is_debug2() && glog << "Error ellipse (95% confidence): major axis: " << major_axis
                             << ", minor axis: " << minor_axis
                             << ", rotation angle: " << rot_angle * 180 / pi << " deg" << std::endl;

#ifdef LAMSS_ICEX_HAS_GOBY_MAP
    using namespace goby::middleware::protobuf::map;
    std::string vehicle = "veh" + std::to_string(vehicle_id);
    Feature feature;
    feature.set_id(tagged(vehicle + "_track_" + std::to_string(num_beacons) + "bcn"));
    feature.set_layer(tagged_layer(fixes_layer));
    feature.set_entity(vehicle_name(vehicle_id));
    feature.set_duration(drawing_duration);
    std::stringstream label;
    label << vehicle_name(vehicle_id) << ": " << num_beacons << " buoys, " << std::fixed
          << std::setprecision(1) << auv_pos_error.x_stdev.value() << " m";
    feature.set_label(label.str());
    feature.mutable_style()->set_stroke(fix_colour);
    feature.mutable_style()->set_stroke_width(2);
    feature.mutable_style()->set_fill_opacity(0);

    auto& fix = *feature.add_part();
    fix.mutable_point()->set_x(auv_pos.x / si::meters);
    fix.mutable_point()->set_y(auv_pos.y / si::meters);
    fix.mutable_style()->set_fill(fix_colour);
    fix.mutable_style()->set_vertex_size(5);

    // Goby's ellipse orientation is clockwise from north, of the semi-major axis
    auto& error = *feature.add_part()->mutable_ellipse();
    error.mutable_center()->set_x(auv_pos.x / si::meters);
    error.mutable_center()->set_y(auv_pos.y / si::meters);
    error.set_semi_major(major_axis / 2);
    error.set_semi_minor(minor_axis / 2);
    error.set_orientation(90 - rot_angle * 180 / pi);
    interprocess().publish<goby::middleware::map::groups::feature>(feature);
#else
    std::vector<std::pair<double, double>> ellipse_points;

    for (double sweep_angle = 0; sweep_angle < 2 * pi;
         sweep_angle += 2 * pi / cfg().ellipse_num_points())
    {
        double center_x = auv_pos.x / si::meters;
        double center_y = auv_pos.y / si::meters;

        double x = major_axis / 2 * cos(rot_angle) * cos(sweep_angle) +
                   minor_axis / 2 * cos(rot_angle + pi / 2) * sin(sweep_angle) + center_x;
        double y = major_axis / 2 * sin(rot_angle) * cos(sweep_angle) +
                   minor_axis / 2 * sin(rot_angle + pi / 2) * sin(sweep_angle) + center_y;

        ellipse_points.push_back(std::make_pair(x, y));
    }

    lamss::core::VIEW_SEGLIST seglist;
    seglist.set_label(tagged("veh" + std::to_string(vehicle_id) + "_track_" +
                             std::to_string(num_beacons) + "bcn") +
                      "_error");
    for (auto xy : ellipse_points)
    {
        seglist.add_point_x(xy.first);
        seglist.add_point_y(xy.second);
    }
    interprocess()
        .publish<lamss::core::groups::view_geometry, lamss::core::VIEW_SEGLIST,
                 goby::middleware::MarshallingScheme::PROTOBUF>(seglist);
#endif
}

void lamss::ICEXTracker::publish_range(int vehicle_id, int beacon_id, double x, double y,
                                       double range, [[maybe_unused]] double owtt,
                                       [[maybe_unused]] bool from_group_velocity)
{
    std::string beacon = beacon_name_from_modem_id(beacon_id);
    std::string id = tagged(beacon + "_veh" + std::to_string(vehicle_id));
#ifdef LAMSS_ICEX_HAS_GOBY_MAP
    using namespace goby::middleware::protobuf::map;
    Feature feature;
    feature.set_id(id);
    feature.set_layer(tagged_layer(ranges_layer));
    feature.set_entity(vehicle_name(vehicle_id));
    feature.set_duration(drawing_duration);
    std::stringstream label;
    label << beacon << ": " << std::fixed << std::setprecision(3) << owtt << " s, "
          << std::setprecision(0) << range << " m";
    feature.set_label(label.str());
    feature.mutable_style()->set_stroke(range_colour);
    feature.mutable_style()->set_stroke_width(1);
    feature.mutable_style()->set_fill_opacity(0);
    // a range from the fallback sound speed, not the virtual ocean's group velocity
    feature.mutable_style()->set_dashed(!from_group_velocity);
    auto& circle = *feature.add_part()->mutable_circle();
    circle.mutable_center()->set_x(x);
    circle.mutable_center()->set_y(y);
    circle.set_radius(range);
    interprocess().publish<goby::middleware::map::groups::feature>(feature);
#else
    lamss::core::ViewCircle circle;
    circle.set_label(id);
    circle.set_center_x(x);
    circle.set_center_y(y);
    circle.set_radius(range);
    interprocess().publish<lamss::core::groups::view_geometry>(circle);
#endif
}

void lamss::ICEXTracker::clear_drawings(int vehicle_id)
{
    std::vector<std::string> ids;
    for (auto it = modem_id_to_driver_.right.begin(), end = modem_id_to_driver_.right.end();
         it != end; ++it)
        ids.push_back(
            tagged(beacon_name_from_driver_index(it->first) + "_veh" + std::to_string(vehicle_id)));
    std::vector<std::string> fixes;
    for (int num_beacons = 2; num_beacons <= max_beacon_count; ++num_beacons)
        fixes.push_back(tagged("veh" + std::to_string(vehicle_id) + "_track_" +
                               std::to_string(num_beacons) + "bcn"));

#ifdef LAMSS_ICEX_HAS_GOBY_MAP
    for (const auto& id : ids)
    {
        goby::middleware::protobuf::map::Feature feature;
        feature.set_id(id);
        feature.set_active(false);
        interprocess().publish<goby::middleware::map::groups::feature>(feature);
    }
    for (const auto& id : fixes)
    {
        goby::middleware::protobuf::map::Feature feature;
        feature.set_id(id);
        feature.set_active(false);
        interprocess().publish<goby::middleware::map::groups::feature>(feature);
    }
#else
    for (const auto& id : ids)
    {
        lamss::core::ViewCircle circle;
        circle.set_label(id);
        circle.set_active(false);
        interprocess().publish<lamss::core::groups::view_geometry>(circle);
    }
    for (const auto& id : fixes)
    {
        lamss::core::VIEW_SEGLIST seglist;
        seglist.set_label(id + "_error");
        interprocess()
            .publish<lamss::core::groups::view_geometry, lamss::core::VIEW_SEGLIST,
                     goby::middleware::MarshallingScheme::PROTOBUF>(seglist);
    }
#endif
}
