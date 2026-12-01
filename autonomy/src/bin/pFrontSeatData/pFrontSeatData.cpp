// Copyright 2023-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include "goby/moos/goby_moos_app.h"
#include "goby/moos/moos_geodesy.h"
#include <MOOS/libMOOS/Utils/MOOSUtilityFunctions.h>
#include <cmath>
#include <unordered_map>

#include "pFrontSeatData_config.pb.h"

using goby::glog;
using lamss::autonomy::pFrontSeatDataConfig;

const double bathy_z_not_present = 99999;

class pFrontSeatData : public goby::moos::GobyMOOSApp
{
  public:
    static pFrontSeatData* get_instance();

  private:
    pFrontSeatData(pFrontSeatDataConfig& cfg);
    ~pFrontSeatData() {}

    void loop() override; // from GobyMOOSApp

    void handle_fs_latitude(const CMOOSMsg& msg);
    void handle_fs_longitude(const CMOOSMsg& msg);
    void handle_fs_republish(const CMOOSMsg& msg);
    void handle_bathy_z(const CMOOSMsg& msg);

  private:
    static pFrontSeatDataConfig cfg_;
    static pFrontSeatData* inst_;

    double last_utm_check_at_;
    goby::moos::CMOOSGeodesy geodesy_;
    std::unordered_map<std::string, double> location_;
    std::unordered_map<std::string, double> republish_;

    double last_bathy_z_;
};

int main(int argc, char* argv[])
{
    // Invoke Goby's main loop to call our code
    return goby::moos::run<pFrontSeatData>(argc, argv);
}

pFrontSeatDataConfig pFrontSeatData::cfg_;
pFrontSeatData* pFrontSeatData::inst_ = nullptr;

pFrontSeatData* pFrontSeatData::get_instance()
{
    if (!inst_)
        inst_ = new pFrontSeatData(cfg_);

    return inst_;
}

pFrontSeatData::pFrontSeatData(pFrontSeatDataConfig& cfg) : goby::moos::GobyMOOSApp(&cfg)
{
    last_utm_check_at_ = -1;             // Sentinel to publish initial values
    last_bathy_z_ = bathy_z_not_present; // Sentinel to avoid bad output
    geodesy_.Initialise(cfg_.common().lat_origin(), cfg_.common().lon_origin());

    // Track vehicle position from the vehicle model
    subscribe("FRONTSEAT_LATITUDE", &pFrontSeatData::handle_fs_latitude, this);
    subscribe("FRONTSEAT_LONGITUDE", &pFrontSeatData::handle_fs_longitude, this);

    // Track other vehicle info solely for republishing
    subscribe("FRONTSEAT_Z", &pFrontSeatData::handle_fs_republish, this);
    subscribe("FRONTSEAT_DEPTH", &pFrontSeatData::handle_fs_republish, this);
    subscribe("FRONTSEAT_SPEED", &pFrontSeatData::handle_fs_republish, this);
    subscribe("FRONTSEAT_HEADING", &pFrontSeatData::handle_fs_republish, this);
    subscribe("FRONTSEAT_YAW", &pFrontSeatData::handle_fs_republish, this);
    subscribe("FRONTSEAT_PITCH", &pFrontSeatData::handle_fs_republish, this);
    subscribe("FRONTSEAT_ROLL", &pFrontSeatData::handle_fs_republish, this);

    // Track BATHY_Z to compute vehicle altitude
    subscribe("BATHY_Z", &pFrontSeatData::handle_bathy_z, this);

    glog.is_verbose() && glog << "Initialization complete." << std::endl;
};

void pFrontSeatData::handle_fs_latitude(const CMOOSMsg& msg)
{
    location_["latitude"] = msg.GetDouble();
}

void pFrontSeatData::handle_fs_longitude(const CMOOSMsg& msg)
{
    location_["longitude"] = msg.GetDouble();
}

void pFrontSeatData::handle_fs_republish(const CMOOSMsg& msg)
{
    republish_[msg.GetName()] = msg.GetDouble();
}

void pFrontSeatData::handle_bathy_z(const CMOOSMsg& msg) { last_bathy_z_ = msg.GetDouble(); }

void pFrontSeatData::loop()
{
    double curr_time = MOOSTime();

    // Publish initial values for UTM origin on startup
    if (last_utm_check_at_ < 0) // JUST ONCE
    {
        publish("LAT_ORIGIN", geodesy_.GetOriginLatitude());
        publish("LONG_ORIGIN", geodesy_.GetOriginLongitude());
        last_utm_check_at_ = curr_time;

        glog.is_verbose() && glog << "Initial UTM origin: " << geodesy_.GetOriginLatitude()
                                  << " N, " << geodesy_.GetOriginLongitude() << " E" << std::endl;
    }

    // Publish vehicle altitude
    bool depth_is_present = false;
    double depth;
    auto found = republish_.end();
    if ((found = republish_.find("FRONTSEAT_DEPTH")) != republish_.end())
    {
        depth = found->second;
        depth_is_present = true;
    }
    else if ((found = republish_.find("FRONTSEAT_Z")) != republish_.end())
    {
        depth = -found->second;
        depth_is_present = true;
    }
    if (depth_is_present && (last_bathy_z_ != bathy_z_not_present))
    {
        double altitude = -depth - last_bathy_z_;
        publish("ACTUAL_ALTITUDE", altitude);

        if (cfg_.simulate_dvl_range())
        {
            if (altitude < cfg_.dvl_min_range() || altitude > cfg_.dvl_max_range())
            {
                altitude = 0.0;
            }
        }
        publish("FRONTSEAT_ALTITUDE", altitude);
    }

    // Republish FRONTSEAT_* variables as NAV_* variables for use by pMarinePID and others:
    // Z DEPTH SPEED HEADING YAW PITCH ROLL
    for (auto it = republish_.begin(); it != republish_.end(); ++it)
    {
        // Replace "FRONTSEAT_" with "NAV_"
        const std::string key = "NAV_" + (it->first).substr(10, std::string::npos);
        publish(key, it->second);
    }
    republish_.clear();

    // Check whether we have enough information to track the vehicle location
    if (location_.size() != 2)
        return;

    // Track vehicle position from the vehicle model
    double latitude = location_["latitude"];
    double longitude = location_["longitude"];
    location_.clear();

    // Compute UTM coordinates using the existing origin
    double nav_x, nav_y;
    geodesy_.LatLong2LocalUTM(latitude, longitude, nav_y, nav_x);

    // Periodically update the UTM origin for the front seat
    if (curr_time - last_utm_check_at_ > cfg_.min_update_interval_seconds())
    {
        double offset = sqrt(pow(nav_x, 2) + pow(nav_y, 2));
        glog.is_verbose() && glog << "UTM offset: " << offset << " meters" << std::endl;

        if (offset > cfg_.min_utm_offset_meters())
        {
            // Recompute UTM coordinates
            geodesy_.Initialise(latitude, longitude);
            geodesy_.LatLong2LocalUTM(latitude, longitude, nav_y, nav_x);

            // Publish
            publish("LAT_ORIGIN", latitude);
            publish("LONG_ORIGIN", longitude);

            glog.is_verbose() && glog << "UTM origin: " << geodesy_.GetOriginLatitude() << " N, "
                                      << geodesy_.GetOriginLongitude() << " E" << std::endl;
        }

        // Don't consider updating the UTM origin until the end of the next period
        last_utm_check_at_ = MOOSTime();
    }

    // Publish NAV_X and NAV_Y based on the current vehicle location and UTM origin
    publish("NAV_X", nav_x);
    publish("NAV_Y", nav_y);

    // Publish TRUE_X, TRUE_Y, TRUE_Z to serve a few other legacy apps, like uSimGPS
    publish("TRUE_X", nav_x);
    publish("TRUE_Y", nav_y);
    if ((found = republish_.find("FRONTSEAT_Z")) != republish_.end())
    {
        publish("TRUE_Z", found->second);
    }
}
