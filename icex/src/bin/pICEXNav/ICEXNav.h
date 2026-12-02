// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LAMSS_ICEX_PICEXNAV_H
#define LAMSS_ICEX_PICEXNAV_H

#include <deque>

#include "goby/moos/goby_moos_app.h"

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
    void loop() override {}

    void handle_tracking_result(const CMOOSMsg& msg);
    void handle_nav(const CMOOSMsg& msg);

    struct NavFix
    {
        double time;
        double x;
        double y;
    };

    const ICEXNavConfig& cfg_;
    std::deque<NavFix> nav_;
    static ICEXNav* inst_;
};
} // namespace icex
} // namespace lamss

#endif
