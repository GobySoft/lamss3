// Adapted to GDEM database from uSimSoundVelocityMSEAS
// Copyright 2015 Stephanie Petillo (stephanie@gobysoft.org)
//                Toby Schneider (toby@gobysoft.org)
//                GobySoft, LLC
//                Massachusetts Institute of Technology
//
// Created: May 30, 2018
// Copyright 2018 Henrik Schmidt,
//                Massachusetts Institute of Technology

#include "uSimCTD_OceanModel.h"
#include "goby/util/seawater.h"
#include "netsim/acousticstoolbox/iBellhop_messages.pb.h"
#include <cmath>
#include <ctime>
#include <iostream>
#include <netcdf.h>
#include <string>

using goby::glog;
using namespace goby::util::logger;
using goby::moos::operator<<;

SimCTD_OceanModel* SimCTD_OceanModel::inst_ = 0;

boost::shared_ptr<SimCTD_OceanModelConfig> master_cfg;

int main(int argc, char* argv[]) { return goby::moos::run<SimCTD_OceanModel>(argc, argv); }

SimCTD_OceanModel* SimCTD_OceanModel::get_instance()
{
    if (!inst_)
    {
        master_cfg.reset(new SimCTD_OceanModelConfig);
        inst_ = new SimCTD_OceanModel(*master_cfg);
    }
    return inst_;
}

void SimCTD_OceanModel::delete_instance() { delete inst_; }

SimCTD_OceanModel::SimCTD_OceanModel(SimCTD_OceanModelConfig& cfg)
    : goby::moos::GobyMOOSApp(&cfg), cfg_(cfg), new_origin_(false), last_slow_loop_t_(0)

{
    geodesy_.Initialise(cfg_.common().lat_origin(), cfg_.common().lon_origin());
    moosapp_start_time_ = MOOSTime();

    // Subscribe for MOOSvars
    // set up subscriptions before starting separate thread
    subscribe("NAV_DATA", &SimCTD_OceanModel::handle_nav_data, this);
    subscribe("LAT_ORIGIN", &SimCTD_OceanModel::handle_lat_origin, this);
    subscribe("LONG_ORIGIN", &SimCTD_OceanModel::handle_lon_origin, this);

    lat_origin_ = cfg_.common().lat_origin();
    lon_origin_ = cfg_.common().lon_origin();

    if (cfg_.nc_file_type() == SimCTD_OceanModelConfig::GDEM)
    {
        glog.is(DEBUG1) && glog << "calling initialize_gdem_nc temp" << std::endl;
        Lamss_T.initialize_gdem_nc(cfg_.gdem_temp_file(), lat_origin_, lon_origin_, MOOSTime(),
                                   cfg_.fixed_model_start_time());
        glog.is(DEBUG1) && glog << "calling initialize_gdem_nc sal" << std::endl;
        Lamss_S.initialize_gdem_nc(cfg_.gdem_sal_file(), lat_origin_, lon_origin_, MOOSTime(),
                                   cfg_.fixed_model_start_time());
        glog.is(DEBUG1) && glog << "LamssNetCdf initialized for GDEM" << std::endl;
    }
    else if (cfg_.nc_file_type() == SimCTD_OceanModelConfig::HYCOM)
    {
        glog.is(DEBUG1) && glog << "calling initialize_hycom_nc temp/sal" << std::endl;
        Lamss_TS.initialize_hycom_nc(cfg_.hycom_ts_file(), "ts", lat_origin_, lon_origin_,
                                     MOOSTime(), cfg_.fixed_model_start_time());
        glog.is(DEBUG1) && glog << "LamssNetCdf initialized for HYCOM" << std::endl;
    }
    else if (cfg_.nc_file_type() == SimCTD_OceanModelConfig::MSEAS)
    {
        glog.is(DEBUG1) && glog << "calling initialize_mseas_nc temp/sal" << std::endl;
        Lamss_TS.initialize_mseas_nc(cfg_.mseas_file_path(), lat_origin_, lon_origin_, MOOSTime(),
                                     cfg_.fixed_model_start_time());
        glog.is(DEBUG1) && glog << "LamssNetCdf initialized for MSEAS" << std::endl;
    }
    else
    {
        std::cout << "ERROR - Model File Type not implemented " << std::endl;
        exit(EXIT_FAILURE);
    }
}

SimCTD_OceanModel::~SimCTD_OceanModel() {}

void SimCTD_OceanModel::loop()
{
    double curr_time = MOOSTime();

    // Initialize whewn both LAT and LONG received.
    if (new_origin_)
    {
        geodesy_.Initialise(lat_origin_, lon_origin_);
        new_origin_ = false;
        glog.is(DEBUG1) && glog << "New Lat/Lon Origin" << std::endl;
        if (cfg_.nc_file_type() == SimCTD_OceanModelConfig::GDEM)
        {
            glog.is(DEBUG1) && glog << "calling initialize_gdem_nc temp" << std::endl;
            Lamss_T.initialize_gdem_nc(cfg_.gdem_temp_file(), lat_origin_, lon_origin_, MOOSTime(),
                                       cfg_.fixed_model_start_time());
            glog.is(DEBUG1) && glog << "calling initialize_gdem_nc sal" << std::endl;
            Lamss_S.initialize_gdem_nc(cfg_.gdem_sal_file(), lat_origin_, lon_origin_, MOOSTime(),
                                       cfg_.fixed_model_start_time());
            glog.is(DEBUG1) && glog << "LamssNetCdf initialized for GDEM" << std::endl;
        }
        else if (cfg_.nc_file_type() == SimCTD_OceanModelConfig::HYCOM)
        {
            glog.is(DEBUG1) && glog << "calling initialize_hycom_nc temp/sal" << std::endl;
            Lamss_TS.initialize_hycom_nc(cfg_.hycom_ts_file(), "ts", lat_origin_, lon_origin_,
                                         MOOSTime(), cfg_.fixed_model_start_time());
            glog.is(DEBUG1) && glog << "LamssNetCdf initialized for HYCOM" << std::endl;
        }
        else if (cfg_.nc_file_type() == SimCTD_OceanModelConfig::MSEAS)
        {
            glog.is(DEBUG1) && glog << "calling initialize_mseas_nc temp/sal" << std::endl;
            Lamss_TS.initialize_mseas_nc(cfg_.mseas_file_path(), lat_origin_, lon_origin_,
                                         MOOSTime(), cfg_.fixed_model_start_time());
            glog.is(DEBUG1) && glog << "LamssNetCdf initialized for MSEAS" << std::endl;
        }
    }

    // process some events at a slower rate
    const int slow_loop_period = cfg_.publish_interval();
    if (curr_time > last_slow_loop_t_ + slow_loop_period)
        slow_loop(curr_time);
}

void SimCTD_OceanModel::slow_loop(double curr_time)
{
    // Here we should add slow loop actions.

    if (got_nav_)
    {
        std::vector<double> dep, temp, sal;
        dep.resize(1);
        dep[0] = last_nav_.global_fix().depth();
        double lat = last_nav_.global_fix().lat();
        double lon = last_nav_.global_fix().lon();
        if (cfg_.nc_file_type() == SimCTD_OceanModelConfig::GDEM)
        {
            temp = Lamss_T.get_gdem_profile(lat, lon, dep, cfg_.month());
            sal = Lamss_S.get_gdem_profile(lat, lon, dep, cfg_.month());
        }
        else if (cfg_.nc_file_type() == SimCTD_OceanModelConfig::HYCOM)
            Lamss_TS.get_hycom_profile(lat, lon, dep, curr_time, temp, sal);
        else if (cfg_.nc_file_type() == SimCTD_OceanModelConfig::MSEAS)
            Lamss_TS.get_mseas_profile(lat, lon, dep, curr_time, temp, sal);
        else
        {
            std::cout << "ERROR - Model File Type not implemented " << std::endl;
            exit(EXIT_FAILURE);
        }

        if (dep[0] >= 0)
        {
            double ssp =
                boost::units::quantity<boost::units::si::velocity>(
                    goby::util::seawater::mackenzie_soundspeed(
                        temp.at(0) * boost::units::absolute<boost::units::celsius::temperature>(),
                        sal.at(0), dep[0] * boost::units::si::meters))
                    .value();

            glog.is(DEBUG1) && glog << "depth: " << dep[0] << " temp: " << temp[0]
                                    << " sal: " << sal[0] << " ssp: " << ssp << std::endl;

            //input units: [degC, non-dim, m]
            publish("CTD_SOUND_VELOCITY", ssp);  // to publishes list
            publish("CTD_TEMPERATURE", temp[0]); // to publishes list
            publish("CTD_SALINITY", sal[0]);     // to publishes list
        }
        else
        {
            glog.is(DEBUG1) && glog << "depth: " << dep[0] << " - No sound speed calculated"
                                    << std::endl;
        }
    }

    last_slow_loop_t_ = curr_time;
}

//////////////////////////

void SimCTD_OceanModel::handle_nav_data(const CMOOSMsg& msg)
{
    goby::middleware::frontseat::protobuf::NodeStatus data;
    parse_for_moos(msg.GetString(), &data);

    last_nav_ = data;
    got_nav_ = true;
}

void SimCTD_OceanModel::handle_lat_origin(const CMOOSMsg& msg)
{
    double new_lat = msg.GetDouble();
    if (!isnan(new_lat))
    {
        lat_origin_ = new_lat;
        new_origin_ = true;
    }
}

void SimCTD_OceanModel::handle_lon_origin(const CMOOSMsg& msg)
{
    double new_lon = msg.GetDouble();
    if (!isnan(new_lon))
    {
        lon_origin_ = new_lon;
        new_origin_ = true;
    }
}
