// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cmath>
#include <iomanip>
#include <sstream>

#include "goby/middleware/protobuf/frontseat_data.pb.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "goby/util/constants.h"

#include "lamss/autonomy/operation_reference.pb.h"
#include "lamss/hydroman/internal.pb.h"
#include "lamss/icex/icex_tracking.pb.h"

#include "ICEXNav.h"

using goby::glog;
using namespace goby::util::logger;

namespace
{
std::unique_ptr<lamss::icex::ICEXNavConfig> master_config;
}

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
