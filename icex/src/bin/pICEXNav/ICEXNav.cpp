// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cmath>
#include <iomanip>
#include <sstream>

#include <dccl/binary.h>

#include "goby/middleware/protobuf/frontseat_data.pb.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "goby/util/constants.h"

#include "lamss/autonomy/operation_reference.pb.h"
#include "lamss/hydroman/internal.pb.h"
#include "lamss/icex/icex_tracking.pb.h"

#include "ICEXNav.h"
#include "transmit_swap.h"

using goby::glog;
using namespace goby::util::logger;

namespace
{
std::unique_ptr<lamss::icex::ICEXNavConfig> master_config;
// long enough for pAcommsHandler to have swapped its drivers, or to have started
constexpr double config_retry_seconds = 5;
constexpr int driver_resets_per_swap = 3;
} // namespace

lamss::icex::ICEXNav* lamss::icex::ICEXNav::inst_ = nullptr;

int main(int argc, char* argv[]) { return goby::moos::run<lamss::icex::ICEXNav>(argc, argv); }

lamss::icex::ICEXNav* lamss::icex::ICEXNav::get_instance()
{
    if (!inst_)
    {
        master_config.reset(new ICEXNavConfig);
        inst_ = new ICEXNav();
    }
    return inst_;
}

lamss::icex::ICEXNav::ICEXNav() : goby::moos::GobyMOOSApp(master_config.get()), cfg_(*master_config)
{
    subscribe("ICEX20_TRACKING_VEHICLE_POS_IN", &ICEXNav::handle_tracking_result, this);
    if (cfg_.hydroman())
        subscribe("HYDROMAN_NAV_DATA", &ICEXNav::handle_nav, this);
    if (cfg_.has_transmit_swap())
    {
        subscribe("ICEX_VEHICLE_TRANSMIT_SELECTION_IN", &ICEXNav::handle_transmit_selection, this);
        subscribe("ACOMMS_CONFIG", &ICEXNav::handle_acomms_config, this);
        config_request_time_ = 0;
    }
}

void lamss::icex::ICEXNav::loop()
{
    if (config_request_time_ && MOOSTime() >= *config_request_time_)
    {
        publish("ACOMMS_CONFIG_REQUEST", "pICEXNav");
        config_request_time_ = MOOSTime() + config_retry_seconds;
    }
}

void lamss::icex::ICEXNav::handle_acomms_config(const CMOOSMsg& msg)
{
    goby::apps::moos::protobuf::pAcommsHandlerConfig acomms;
    if (!acomms.ParseFromString(dccl::b64_decode(msg.GetString())))
        return;
    auto modem = transmit_modem(acomms, cfg_.modem_id());
    if (!modem)
        return;
    config_request_time_.reset();
    if (*modem != transmit_modem_)
        glog.is_warn() && glog << "pAcommsHandler transmits on "
                               << VehicleTransmitSelection::TransmitModem_Name(*modem) << ", not "
                               << VehicleTransmitSelection::TransmitModem_Name(transmit_modem_)
                               << std::endl;
    transmit_modem_ = *modem;
    publish("ICEX_VEHICLE_TRANSMIT_MODEM", VehicleTransmitSelection::TransmitModem_Name(*modem));
}

void lamss::icex::ICEXNav::handle_transmit_selection(const CMOOSMsg& msg)
{
    VehicleTransmitSelection selection;
    parse_for_moos(msg.GetString(), &selection);
    if (!selection.IsInitialized() || selection.dest() != cfg_.modem_id())
        return;

    auto cycle =
        transmit_swap_cycle(transmit_modem_, selection.modem(), cfg_.transmit_swap().cycle_10khz(),
                            cfg_.transmit_swap().cycle_25khz(), cfg_.modem_id());
    if (!cycle)
        return;

    glog.is_verbose() && glog << "Transmitting on "
                              << VehicleTransmitSelection::TransmitModem_Name(selection.modem())
                              << std::endl;
    // each reset swaps the primary and listen drivers, but pAcommsHandler only restarts the old
    // primary when a further reset arrives within its backoff, so an odd number above one swaps once
    for (int i = 0; i < driver_resets_per_swap; ++i) publish("ACOMMS_DRIVER_RESET", "Reset");
    std::string serialized;
    serialize_for_moos(&serialized, *cycle);
    publish("ACOMMS_MAC_CYCLE_UPDATE", serialized);
    transmit_modem_ = selection.modem();
    config_request_time_ = MOOSTime() + config_retry_seconds;
}

void lamss::icex::ICEXNav::handle_nav(const CMOOSMsg& msg)
{
    goby::middleware::frontseat::protobuf::NodeStatus status;
    parse_for_moos(msg.GetString(), &status);
    if (!status.has_local_fix())
        return;
    nav_.push_back({status.time(), status.local_fix().x(), status.local_fix().y()});
    while (!nav_.empty() && nav_.front().time < status.time() - cfg_.nav_buffer_seconds())
        nav_.pop_front();
}

void lamss::icex::ICEXNav::handle_tracking_result(const CMOOSMsg& msg)
{
    TrackingResult result;
    parse_for_moos(msg.GetString(), &result);
    if (!result.IsInitialized() || result.dest() != cfg_.modem_id())
        return;

    const auto& correction = result.vehicle_pos();
    const bool corrected = !std::isnan(correction.dx()) && !std::isnan(correction.dy()) &&
                           !std::isnan(correction.x_stdev()) && !std::isnan(correction.y_stdev());

    const double heading = result.hydrohole_drift().heading() * goby::util::pi<double> / 180;
    const double speed = result.hydrohole_drift().speed();
    const bool drift_known = std::isfinite(heading) && std::isfinite(speed);

    const auto& hydrohole = result.hydrohole_pos();
    if (std::isfinite(hydrohole.x()) && std::isfinite(hydrohole.y()))
    {
        // the operation (op region, abort point, deploy patterns) moves with the camp
        lamss::autonomy::OperationReference camp;
        camp.set_time(result.vehicle_tx_time());
        camp.set_x(hydrohole.x());
        camp.set_y(hydrohole.y());
        if (drift_known)
        {
            camp.set_x_velocity(speed * std::sin(heading));
            camp.set_y_velocity(speed * std::cos(heading));
        }
        camp.set_acomms_contact(true);
        camp.set_vehicle_fix(corrected);
        std::string serialized;
        serialize_for_moos(&serialized, camp);
        publish("OPERATION_REFERENCE", serialized);
    }

    if (!cfg_.hydroman())
        return;

    // HydroMAN's pHM_DVLProcessor reads hydroman.internal.STATE as text, without a type prefix
    std::stringstream drift;
    drift << std::setprecision(std::numeric_limits<double>::digits10) << "time: " << MOOSTime()
          << " vel_xdot: " << speed * std::sin(heading)
          << " vel_ydot: " << speed * std::cos(heading);
    publish("ICECAMP_DRIFT", drift.str());

    if (!corrected)
        return;

    // the correction is to where the vehicle said it was when it transmitted, which HydroMAN put there
    auto at_transmit = std::find_if(nav_.begin(), nav_.end(), [&](const NavFix& fix)
                                    { return fix.time >= result.vehicle_tx_time(); });
    if (at_transmit == nav_.end())
    {
        glog.is_warn() && glog << "No HydroMAN solution at or after the transmit time "
                               << std::setprecision(15) << result.vehicle_tx_time()
                               << "; dropping the TrackingResult" << std::endl;
        return;
    }

    lamss::hydroman::HydromanInternal update;
    auto& track = *update.mutable_track_update();
    track.set_time(result.vehicle_tx_time());
    track.set_vehicle_x(at_transmit->x + correction.dx());
    track.set_vehicle_y(at_transmit->y + correction.dy());
    track.set_vehicle_x_stdev(correction.x_stdev());
    track.set_vehicle_y_stdev(correction.y_stdev());
    track.set_vehicle_corr_xy(std::isnan(correction.corr_xy()) ? 0 : correction.corr_xy());
    std::string serialized;
    serialize_for_moos(&serialized, update);
    publish("HYDROMAN_ICEX_TRACK_UPDATE", serialized);
    glog.is_verbose() && glog << "Track update: " << track.ShortDebugString() << std::endl;
}
