// Copyright 2011-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include <signal.h>

#include <algorithm>

#include <boost/bind/bind.hpp>

#include "goby/moos/moos_protobuf_helpers.h"
#include "lamss/sonar/durip/durip.h"
#include "lamss/sonar/durip/util.h"

#include "iDurip.h"

using goby::glog;
using lamss::sonar::ArrayNavigation;
using lamss::sonar::iDuripConfig;
using lamss::sonar::NASSample;
using lamss::sonar::durip::DM7820DuripController;
using lamss::sonar::durip::pi;

boost::shared_ptr<iDuripConfig> pcfg;
CiDurip* CiDurip::inst_ = 0;

static const double RAD2DEG = 180 / pi;
static const double DEG2RAD = pi / 180;

void sig_handler(int)
{
    std::cout << "Caught signal, exiting!" << std::endl;
    DM7820DuripController::stop();
    exit(EXIT_FAILURE);
}

CiDurip* CiDurip::get_instance()
{
    if (!inst_)
    {
        pcfg.reset(new iDuripConfig);
        inst_ = new CiDurip(*pcfg);
    }
    return inst_;
}

CiDurip::CiDurip(iDuripConfig& cfg)
    : goby::moos::GobyMOOSApp(&cfg), cfg_(cfg), driver_started_(false)
{
    subscribe("NAV_HEADING");
    subscribe("NAV_X");
    subscribe("NAV_Y");
    subscribe("NAV_Z");

    CMOOSApp::EnableIterateWithoutComms(true);
}

void CiDurip::read_configuration()
{
    (*cfg_.mutable_durip_config()) = DM7820DuripController::set_cfg(cfg_.durip_config());

    glog << "publishing directory [" << cfg_.durip_config().file_write_directory()
         << "] to variable [" << cfg_.directory_moos_var() << "]" << std::endl;

    publish(cfg_.directory_moos_var(), cfg_.durip_config().file_write_directory());
    using boost::placeholders::_1;
    using boost::placeholders::_2;
    DM7820DuripController::signal_new_file.connect(boost::bind(&CiDurip::new_frame, this, _1, _2));
    DM7820DuripController::signal_nas_data.connect(boost::bind(&CiDurip::new_nas, this, _1));
}

void CiDurip::loop()
{
    if (!driver_started_)
    {
        DM7820DuripController::start();
        driver_started_ = true;

        glog << "reading our configuration..." << std::endl;
        read_configuration();
        glog << "\t...success." << std::endl;

        // unblock signals
        sigset_t empty_mask;
        sigemptyset(&empty_mask);
        pthread_sigmask(SIG_SETMASK, &empty_mask, 0);

        struct sigaction action = {};
        action.sa_handler = &sig_handler;
        sigemptyset(&action.sa_mask);

        sigaction(SIGINT, &action, 0);
        sigaction(SIGTERM, &action, 0);
        sigaction(SIGQUIT, &action, 0);
    }

    try
    {
        DM7820DuripController::do_work();
    }
    catch (std::exception& e)
    {
        glog << goby::util::logger::warn << " caught exception in lib_durip: " << e.what()
             << std::endl;
    }
}

void CiDurip::new_frame(unsigned frame_number, const std::string& aco_file_name)
{
    glog << "publishing frame number [" << frame_number << "] to variable ["
         << cfg_.frame_moos_var() << "]" << std::endl;
    publish(cfg_.frame_moos_var(), static_cast<double>(frame_number));
    publish(cfg_.aco_file_name_moos_var(), aco_file_name);
}

void CiDurip::new_nas(const NASSample& nas)
{
    glog << "Got new NAS sample: " << nas.DebugString() << std::endl;

    // calibrate the NAS samples
    // ALL newly declared values are in radians until final publish (for heading)
    double calibrated_hdg_fore =
        (nas.hdg_fore() + cfg_.calibration().hdg_fore_offset()) *
        DEG2RAD; // heading is read from array in degrees, calibration also given in degrees
    double calibrated_hdg_aft = (nas.hdg_aft() + cfg_.calibration().hdg_aft_offset()) * DEG2RAD;
    double calibrated_pitch_fore =
        (nas.pitch_fore() + cfg_.calibration().pitch_fore_offset()) *
        DEG2RAD; // pitch is read from array in degrees, calibration also given in degrees
    double calibrated_pitch_aft =
        (nas.pitch_aft() + cfg_.calibration().pitch_aft_offset()) * DEG2RAD;

    // compute running median value
    hdg_fore_history_.push_back(calibrated_hdg_fore);
    hdg_aft_history_.push_back(calibrated_hdg_aft);
    pitch_fore_history_.push_back(calibrated_pitch_fore);
    pitch_aft_history_.push_back(calibrated_pitch_aft);

    // an empty history has no median
    const std::size_t window = std::max<std::size_t>(1, cfg_.nas_averaging_window_length());
    while (hdg_fore_history_.size() > window) hdg_fore_history_.pop_front();

    while (hdg_aft_history_.size() > window) hdg_aft_history_.pop_front();

    while (pitch_fore_history_.size() > window) pitch_fore_history_.pop_front();

    while (pitch_aft_history_.size() > window) pitch_aft_history_.pop_front();

    double avg_heading, avg_pitch, ael_x_offset, ael_y_offset;
    lamss::sonar::durip::compute_average_nas_values(
        hdg_fore_history_, hdg_aft_history_, pitch_fore_history_, pitch_aft_history_,
        cfg_.inline_array_offset(), dynamic_vars()["NAV_HEADING"].GetDouble() * DEG2RAD,
        &avg_heading, &avg_pitch, &ael_x_offset, &ael_y_offset);

    if (cfg_.has_heading_moos_var())
        publish(cfg_.heading_moos_var(), lamss::sonar::durip::wrap_angle_0_2pi(avg_heading) *
                                             RAD2DEG); // publish as degrees [0, 360)

    if (cfg_.has_pitch_moos_var())
        publish(cfg_.pitch_moos_var(),
                lamss::sonar::durip::wrap_angle_npi_pi(avg_pitch)); // publish as radians [-pi, pi)

    std::string out;
    serialize_for_moos(&out, nas);
    publish(cfg_.nas_moos_var(), out);

    // Publishing AEL_NAV PB message for trackers
    double ael_x = dynamic_vars()["NAV_X"].GetDouble() + ael_x_offset;
    double ael_y = dynamic_vars()["NAV_Y"].GetDouble() + ael_y_offset;
    double ael_z =
        dynamic_vars()["NAV_Z"].GetDouble() + cfg_.inline_array_offset() * sin(avg_pitch);

    // HS 02092017: Changed to publishing ael_x/y instead of ael_x/y_offset
    // for compatibility with pLamssAEL and trackers

    if (cfg_.has_x_moos_var() && cfg_.has_y_moos_var())
    {
        publish(cfg_.x_moos_var(), ael_x);
        publish(cfg_.y_moos_var(), ael_y);
    }

    ArrayNavigation ael_nav;
    ael_nav.set_ael_utc(nas.time());
    ael_nav.set_ael_x(ael_x);
    ael_nav.set_ael_y(ael_y);
    ael_nav.set_ael_z(ael_z);
    ael_nav.set_ael_heading(lamss::sonar::durip::wrap_angle_0_2pi(avg_heading) * RAD2DEG);
    ael_nav.set_ael_pitch(lamss::sonar::durip::wrap_angle_npi_pi(avg_pitch));
    ael_nav.set_ael_roll(0.0);

    std::string array_nav;
    serialize_for_moos(&array_nav, ael_nav);
    publish(cfg_.ael_nav_var(), array_nav);
}
