// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include "goby/time/legacy.h"
#include "goby/util/constants.h"

#include <boost/algorithm/string.hpp>
#include <boost/units/base_units/imperial/yard.hpp>
#include <boost/units/cmath.hpp>
#include <boost/units/io.hpp>
#include <boost/units/systems/angle/degrees.hpp>
#include <boost/units/systems/si.hpp>

#include "ivp/NodeRecord.h"

#include "uSimICEXMotion.h"

using goby::glog;
using namespace goby::util::logger;
namespace si = boost::units::si;
using boost::units::quantity;

boost::shared_ptr<SimICEXMotionConfig> master_config;
SimICEXMotion* SimICEXMotion::inst_ = 0;

int main(int argc, char* argv[]) { return goby::moos::run<SimICEXMotion>(argc, argv); }

SimICEXMotion* SimICEXMotion::get_instance()
{
    if (!inst_)
    {
        master_config.reset(new SimICEXMotionConfig);
        inst_ = new SimICEXMotion(*master_config);
    }
    return inst_;
}

void SimICEXMotion::delete_instance() { delete inst_; }

SimICEXMotion::SimICEXMotion(SimICEXMotionConfig& cfg)
    : goby::moos::GobyMOOSApp(&cfg),
      cfg_(cfg),
      camp_x_(cfg_.camp_start_x()),
      camp_y_(cfg_.camp_start_y()),
      camp_azimuth_(0),
      camp_lat_(0),
      camp_lon_(0),
      hp_x_(cfg_.beacon_size(), 0),
      hp_y_(cfg_.beacon_size(), 0),
      // send node report 100 ms after start of second
      last_camp_line_t_(std::round(goby::time::SystemClock::now<goby::time::SITime>().value()) +
                        0.1)
{
    if (!geodesy_.Initialise(cfg_.common().lat_origin(), cfg_.common().lon_origin()))
        glog.is(DIE) && glog << "could not initialize MOOS geodesy" << std::endl;

    for (int i = 0, n = cfg_.beacon_size(); i < n; ++i)
    {
        hp_x_[i] = camp_x_ + cfg_.beacon(i).dx();
        hp_y_[i] = camp_y_ + cfg_.beacon(i).dy();

        if (cfg_.beacon(i).has_depth_updates_var())
            subscribe(cfg_.beacon(i).depth_updates_var(), [this, i](const CMOOSMsg& msg)
                      { cfg_.mutable_beacon(i)->set_depth(msg.GetDouble()); });
    }
}

SimICEXMotion::~SimICEXMotion() {}

void SimICEXMotion::loop()
{
    double now = goby::time::SystemClock::now<goby::time::SITime>().value();
    if (now > last_camp_line_t_ + CAMP_LINE_PERIOD)
    {
        write_camp_line();
        last_camp_line_t_ += CAMP_LINE_PERIOD;
    }
}

void SimICEXMotion::write_camp_line()
{
    // move camp from prior update
    double translation_angle = (90 - cfg_.camp_drift_heading()) * goby::util::pi<double> / 180;
    camp_x_ += CAMP_LINE_PERIOD * cfg_.camp_drift_speed() * std::cos(translation_angle);
    camp_y_ += CAMP_LINE_PERIOD * cfg_.camp_drift_speed() * std::sin(translation_angle);
    camp_azimuth_ += CAMP_LINE_PERIOD * cfg_.camp_rotation_ang_vel();

    NodeRecord node_report(cfg_.camp_name(), "icecamp");

    quantity<si::plane_angle> th(camp_azimuth_ * boost::units::degree::degrees);

    auto now = goby::time::SystemClock::now<goby::time::SITime>();

    for (int hydrophone_i = 0; hydrophone_i < cfg_.beacon_size(); ++hydrophone_i)
    {
        quantity<si::length> hp_x, hp_y;

        switch (cfg_.beacon(hydrophone_i).motion().type())
        {
            case SimICEXMotionConfig::Buoy::BuoyMotion::BUOY_COUPLED_TO_CAMP:
            {
                std::pair<quantity<si::length>, quantity<si::length>> hydrophone_en =
                    rotate(std::make_pair(cfg_.beacon(hydrophone_i).dx() * si::meters,
                                          cfg_.beacon(hydrophone_i).dy() * si::meters),
                           th);
                hp_x = camp_x_ * si::meters + hydrophone_en.first;
                hp_y = camp_y_ * si::meters + hydrophone_en.second;
                break;
            }

            case SimICEXMotionConfig::Buoy::BuoyMotion::BUOY_SEPARATE_FLOW:
            {
                double translation_angle =
                    (90 - cfg_.beacon(hydrophone_i).motion().drift_heading()) *
                    goby::util::pi<double> / 180;
                hp_x_[hydrophone_i] += CAMP_LINE_PERIOD *
                                       cfg_.beacon(hydrophone_i).motion().drift_speed() *
                                       std::cos(translation_angle);
                hp_y_[hydrophone_i] += CAMP_LINE_PERIOD *
                                       cfg_.beacon(hydrophone_i).motion().drift_speed() *
                                       std::sin(translation_angle);

                hp_x = hp_x_[hydrophone_i] * si::meters;
                hp_y = hp_y_[hydrophone_i] * si::meters;
                break;
            }
        }

        NodeRecord node_report_hydrophone("h" + goby::util::as<std::string>(hydrophone_i + 1),
                                          "hydrophone");
        double hp_lat, hp_lon;
        if (geodesy_.UTM2LatLong(hp_x / si::meters, hp_y / si::meters, hp_lat, hp_lon))
        {
            node_report_hydrophone.setX(hp_x / si::meters);
            node_report_hydrophone.setY(hp_y / si::meters);
            node_report_hydrophone.setLat(hp_lat);
            node_report_hydrophone.setLon(hp_lon);
            node_report_hydrophone.setTimeStamp(now / boost::units::si::seconds);
            node_report_hydrophone.setDepth(cfg_.beacon(hydrophone_i).depth());
            node_report_hydrophone.setSpeed(cfg_.camp_drift_speed());
            node_report_hydrophone.setHeading(cfg_.camp_drift_heading());
            publish("NODE_REPORT_HYDROPHONE_" + goby::util::as<std::string>(hydrophone_i + 1),
                    node_report_hydrophone.getSpec());
            if (cfg_.beacons_on_node_report())
                publish("NODE_REPORT", node_report_hydrophone.getSpec());
        }
    }

    node_report.setX(camp_x_);
    node_report.setY(camp_y_);

    if (geodesy_.UTM2LatLong(camp_x_, camp_y_, camp_lat_, camp_lon_))
    {
        node_report.setLat(camp_lat_);
        node_report.setLon(camp_lon_);
    }

    node_report.setTimeStamp(now / boost::units::si::seconds);
    node_report.setDepth(cfg_.camp_modem_depth());
    node_report.setSpeed(cfg_.camp_drift_speed());
    node_report.setHeading(cfg_.camp_drift_heading());
    publish("NODE_REPORT", node_report.getSpec());
}

// th is azimuth angle (positive clockwise)
std::pair<quantity<si::length>, quantity<si::length>>
SimICEXMotion::rotate(std::pair<quantity<si::length>, quantity<si::length>> xy,
                      quantity<si::plane_angle> th)
{
    using boost::units::cos;
    using boost::units::sin;

    return std::make_pair(xy.first * cos(th) + xy.second * sin(th),
                          -xy.first * sin(th) + xy.second * cos(th));
}
