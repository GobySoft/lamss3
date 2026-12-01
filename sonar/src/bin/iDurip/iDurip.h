// Copyright 2011-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef iDuripH
#define iDuripH

#include <deque>

#include "iDurip_config.pb.h"

#include "goby/version.h"
#if GOBY_VERSION_MAJOR >= 2
#include "goby/moos/goby_moos_app.h"
#else
#include "goby/moos/libmoos_util/tes_moos_app.h"
#endif

#include "iDurip_config.pb.h"
#include <math.h>

#include "lamss/lib_lamss_protobuf/ArrayNavigation.pb.h"

class CiDurip :
#if GOBY_VERSION_MAJOR < 2
    public TesMoosApp
{
    typedef TesMoosApp goby::moos::GobyMOOSApp;
#else
    public goby::moos::GobyMOOSApp
{
#endif
  public:
    static CiDurip* get_instance();

  private:
    CiDurip(iDuripConfig& cfg);
    void loop();
    void read_configuration();

    void subscribe(const std::string& var)
    {
        goby::moos::GobyMOOSApp::subscribe(var, &CiDurip::inbox, this);
    }

    void inbox(const CMOOSMsg& msg) {}

    void new_frame(unsigned frame_number, const std::string& aco_file_name);
    void new_nas(const NASSample nas);

  private:
    std::deque<double> hdg_fore_history_;
    std::deque<double> hdg_aft_history_;
    std::deque<double> pitch_fore_history_;
    std::deque<double> pitch_aft_history_;

    bool driver_started_;

    iDuripConfig& cfg_;
    static CiDurip* inst_;
};

#endif
