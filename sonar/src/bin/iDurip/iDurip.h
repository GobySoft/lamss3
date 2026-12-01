// Copyright 2011-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef iDuripH
#define iDuripH

#include <deque>

#include "goby/moos/goby_moos_app.h"

#include "iDurip_config.pb.h"
#include "lamss/sonar/array_navigation.pb.h"
#include "lamss/sonar/durip.pb.h"

class CiDurip : public goby::moos::GobyMOOSApp
{
  public:
    static CiDurip* get_instance();

  private:
    CiDurip(lamss::sonar::iDuripConfig& cfg);
    void loop() override;
    void read_configuration();

    void subscribe(const std::string& var)
    {
        goby::moos::GobyMOOSApp::subscribe(var, &CiDurip::inbox, this);
    }

    void inbox(const CMOOSMsg&) {}

    void new_frame(unsigned frame_number, const std::string& aco_file_name);
    void new_nas(const lamss::sonar::NASSample& nas);

  private:
    std::deque<double> hdg_fore_history_;
    std::deque<double> hdg_aft_history_;
    std::deque<double> pitch_fore_history_;
    std::deque<double> pitch_aft_history_;

    lamss::sonar::iDuripConfig& cfg_;
    bool driver_started_;

    static CiDurip* inst_;
};

#endif
