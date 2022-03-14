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
#include <cmath>
#include <ctime>
#include "netsim/acousticstoolbox/iBellhop_messages.pb.h"
#include <string>
#include <iostream>
#include <netcdf.h>

using goby::glog;
using namespace goby::util::logger;
using goby::moos::operator<<;

SimADCP_OceanModel* SimADCP_OceanModel::inst_ = 0;

boost::shared_ptr<SimADCP_OceanModelConfig> master_cfg;


int main(int argc, char* argv[])
{
  return goby::moos::run<SimADCP_OceanModel>(argc, argv);
}

SimADCP_OceanModel* SimADCP_OceanModel::get_instance()
{
  if(!inst_)
  {
      master_cfg.reset(new SimADCP_OceanModelConfig);
      inst_ = new SimADCP_OceanModel(*master_cfg);
  }
  return inst_;
}

void SimADCP_OceanModel::delete_instance()
{
  delete inst_;
}

SimADCP_OceanModel::SimADCP_OceanModel(SimADCP_OceanModelConfig& cfg)
  : goby::moos::GobyMOOSApp(&cfg),
    cfg_(cfg),
    last_slow_loop_t_(0)

{
  geodesy_.Initialise(cfg_.common().lat_origin(), cfg_.common().lon_origin());
  moosapp_start_time_ = MOOSTime();
  
  // Subscribe for MOOSvars
    // set up subscriptions before starting separate thread
  subscribe("IFS_DATA_IN", &SimADCP_OceanModel::handle_ifs_data, this);    

  if ( cfg_.nc_file_type() == SimADCP_OceanModelConfig::HYCOM )
    {
      glog.is(DEBUG1) && glog << "calling initialize_hycom_nc u_vel/v_vel" << std::endl;
      Lamss_UV.initialize_hycom_nc(cfg_.hycom_uv_file(),"uv",
				 cfg_.common().lat_origin(),
				 cfg_.common().lon_origin(),
				 MOOSTime(),
				 cfg_.fixed_model_start_time());
      glog.is(DEBUG1) && glog << "LamssNetCdf initialized for HYCOM" << std::endl;
    }
  else
    {
	  std::cout<<"ERROR - Model File Type not implemented " << std::endl;
	  exit(EXIT_FAILURE);
    }
}


SimADCP_OceanModel::~SimADCP_OceanModel()
{
    
}


void SimADCP_OceanModel::loop()
{

  double curr_time = MOOSTime();

   // process some events at a slower rate
  const int slow_loop_period = cfg_.publish_interval();
    if(curr_time > last_slow_loop_t_ + slow_loop_period)
      slow_loop(curr_time);
}


void SimADCP_OceanModel::slow_loop(double curr_time)
{
  // Here we should add slow loop actions.

  if ( got_nav_ )
    {
      std::vector<double> dep, u_vel, v_vel;
      dep.resize(1);
      dep[0] = last_nav_.global_fix().depth();
      double lat = last_nav_.global_fix().lat();
      double lon = last_nav_.global_fix().lon();

      if ( cfg_.nc_file_type() == SimADCP_OceanModelConfig::HYCOM )
	Lamss_UV.get_hycom_profile(lat,lon,dep,curr_time,u_vel,v_vel);
      else
	{
	  std::cout<<"ERROR - Model File Type not implemented " << std::endl;
	  exit(EXIT_FAILURE);
	}

      glog.is(DEBUG1) && glog << "depth: " << dep[0]
			      << " u_vel: " << u_vel[0]
			      << " v_vel: " << v_vel[0]
			      << std::endl;
      
					  //input units: [degC, non-dim, m]
      publish("ADCP_CURRENT_X", u_vel[0]);	// to publishes list
      publish("ADCP_CURRENT_Y", v_vel[0]);	// to publishes list
    }
      

  last_slow_loop_t_ = curr_time;
}

//////////////////////////

void SimADCP_OceanModel::handle_ifs_data(const CMOOSMsg& msg)
{
    goby::middleware::frontseat::protobuf::InterfaceData data;
    parse_for_moos(msg.GetString(), &data);

    if(data.has_node_status())
    {
        last_nav_ = data.node_status();
	got_nav_ = true;
    }
}


