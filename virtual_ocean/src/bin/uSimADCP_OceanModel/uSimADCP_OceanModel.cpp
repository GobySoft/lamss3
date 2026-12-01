// Adapted to GDEM database from uSimSoundVelocityMSEAS
// Copyright 2015 Stephanie Petillo (stephanie@gobysoft.org)
//                Toby Schneider (toby@gobysoft.org)
//                GobySoft, LLC
//                Massachusetts Institute of Technology
//
// Created: May 30, 2018
// Copyright 2018 Henrik Schmidt,
//                Massachusetts Institute of Technology

#include "uSimADCP_OceanModel.h"
#include "goby/util/sci.h"
#include "netsim/acousticstoolbox/iBellhop_messages.pb.h"
#include <cmath>
#include <ctime>
#include <iostream>
#include <netcdf.h>
#include <string>

using goby::glog;
using namespace goby::util::logger;
using goby::moos::operator<<;

SimADCP_OceanModel* SimADCP_OceanModel::inst_ = 0;

boost::shared_ptr<SimADCP_OceanModelConfig> master_cfg;

int main(int argc, char* argv[]) { return goby::moos::run<SimADCP_OceanModel>(argc, argv); }

SimADCP_OceanModel* SimADCP_OceanModel::get_instance()
{
    if (!inst_)
    {
        master_cfg.reset(new SimADCP_OceanModelConfig);
        inst_ = new SimADCP_OceanModel(*master_cfg);
    }
    return inst_;
}

void SimADCP_OceanModel::delete_instance() { delete inst_; }

SimADCP_OceanModel::SimADCP_OceanModel(SimADCP_OceanModelConfig& cfg)
    : goby::moos::GobyMOOSApp(&cfg), cfg_(cfg), new_origin_(false), last_slow_loop_t_(0)

{
    geodesy_.Initialise(cfg_.common().lat_origin(), cfg_.common().lon_origin());
    moosapp_start_time_ = MOOSTime();

    // Subscribe for MOOSvars
    // set up subscriptions before starting separate thread
    subscribe("NAV_DATA", &SimADCP_OceanModel::handle_nav_data, this);
    subscribe("LAT_ORIGIN", &SimADCP_OceanModel::handle_lat_origin, this);
    subscribe("LONG_ORIGIN", &SimADCP_OceanModel::handle_lon_origin, this);

    lat_origin_ = cfg_.common().lat_origin();
    lon_origin_ = cfg_.common().lon_origin();

    if (cfg_.nc_file_type() == SimADCP_OceanModelConfig::HYCOM)
    {
        glog.is(DEBUG1) && glog << "calling initialize_hycom_nc u_vel/v_vel" << std::endl;
        Lamss_UV.initialize_hycom_nc(cfg_.hycom_uv_file(), "uv", lat_origin_, lon_origin_,
                                     MOOSTime(), cfg_.fixed_model_start_time());
        glog.is(DEBUG1) && glog << "LamssNetCdf initialized for HYCOM" << std::endl;
    }
    else
    {
        std::cout << "ERROR - Model File Type not implemented " << std::endl;
        exit(EXIT_FAILURE);
    }
}

SimADCP_OceanModel::~SimADCP_OceanModel() {}

void SimADCP_OceanModel::loop()
{
    double curr_time = MOOSTime();

    // Initialize whewn both LAT and LONG received.
    if (new_origin_)
    {
        geodesy_.Initialise(lat_origin_, lon_origin_);
        new_origin_ = false;
        glog.is(DEBUG1) && glog << "New Lat/Lon Origin" << std::endl;
        if (cfg_.nc_file_type() == SimADCP_OceanModelConfig::HYCOM)
        {
            glog.is(DEBUG1) && glog << "calling initialize_hycom_nc u_vel/v_vel" << std::endl;
            Lamss_UV.initialize_hycom_nc(cfg_.hycom_uv_file(), "uv", lat_origin_, lon_origin_,
                                         MOOSTime(), cfg_.fixed_model_start_time());
            glog.is(DEBUG1) && glog << "LamssNetCdf initialized for HYCOM" << std::endl;
        }
    }

    // process some events at a slower rate
    const int slow_loop_period = cfg_.publish_interval();
    if (curr_time > last_slow_loop_t_ + slow_loop_period)
        slow_loop(curr_time);
}

void SimADCP_OceanModel::slow_loop(double curr_time)
{
    // Here we should add slow loop actions.

    if (got_nav_)
    {
        std::vector<double> dep, u_vel, v_vel;
        dep.resize(cfg_.number_altitudes());
        for (unsigned int i = 0; i < cfg_.number_altitudes(); i++)
            dep[i] = last_nav_.global_fix().depth() -
                     (cfg_.minimum_altitude() + i * cfg_.altitude_increment());
        double lat = last_nav_.global_fix().lat();
        double lon = last_nav_.global_fix().lon();

        if (cfg_.nc_file_type() == SimADCP_OceanModelConfig::HYCOM)
            Lamss_UV.get_hycom_profile(lat, lon, dep, curr_time, u_vel, v_vel);
        else
        {
            std::cout << "ERROR - Model File Type not implemented " << std::endl;
            exit(EXIT_FAILURE);
        }

        glog.is(DEBUG1) && glog << "depth: " << dep[0] << " u_vel: " << u_vel[0]
                                << " v_vel: " << v_vel[0] << std::endl;

        //input units: [degC, non-dim, m]
        publish("ADCP_CURRENT_X", u_vel[0]); // to publishes list
        publish("ADCP_CURRENT_Y", v_vel[0]); // to publishes list
        // Protobuf message for ADCP profile
        ADCPProfile profile;
        for (unsigned int i = 0; i < dep.size(); i++)
        {
            ADCPValues* sample = profile.add_sample();
            sample->set_depth(dep[i]);
            sample->set_current_east(u_vel[i]);
            sample->set_current_north(v_vel[i]);
        }
        std::string serialized;
        serialize_for_moos(&serialized, profile);
        publish("ADCP_PROFILE", serialized);
    }

    last_slow_loop_t_ = curr_time;
}

//////////////////////////

void SimADCP_OceanModel::handle_nav_data(const CMOOSMsg& msg)
{
    goby::middleware::frontseat::protobuf::NodeStatus data;
    parse_for_moos(msg.GetString(), &data);

    last_nav_ = data;
    got_nav_ = true;
}

void SimADCP_OceanModel::handle_lat_origin(const CMOOSMsg& msg)
{
    double new_lat = msg.GetDouble();
    if (!isnan(new_lat))
    {
        lat_origin_ = new_lat;
        new_origin_ = true;
    }
}

void SimADCP_OceanModel::handle_lon_origin(const CMOOSMsg& msg)
{
    double new_lon = msg.GetDouble();
    if (!isnan(new_lon))
    {
        lon_origin_ = new_lon;
        new_origin_ = true;
    }
}
