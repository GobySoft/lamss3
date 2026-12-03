// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LAMSS_ICEX_PICEXNAV_H
#define LAMSS_ICEX_PICEXNAV_H

#include <deque>
#include <optional>

#include "goby/moos/goby_moos_app.h"

#include "lamss/icex/icex_tracking.pb.h"

#include "config.pb.h"

namespace lamss
{
namespace icex
{
class ICEXNav : public goby::moos::GobyMOOSApp
{
  public:
    static ICEXNav* get_instance();

  private:
    ICEXNav();
    void loop() override;

    void handle_tracking_result(const CMOOSMsg& msg);
    void handle_nav(const CMOOSMsg& msg);
    void handle_transmit_selection(const CMOOSMsg& msg);
    void handle_acomms_config(const CMOOSMsg& msg);

    struct NavFix
    {
        double time;
        double x;
        double y;
    };

    const ICEXNavConfig& cfg_;
    std::deque<NavFix> nav_;
    VehicleTransmitSelection::TransmitModem transmit_modem_{
        VehicleTransmitSelection::TRANSMIT_10KHZ};
    // when to ask pAcommsHandler for its configuration (and so which modem it transmits on)
    std::optional<double> config_request_time_;
    static ICEXNav* inst_;
};
} // namespace icex
} // namespace lamss

#endif
