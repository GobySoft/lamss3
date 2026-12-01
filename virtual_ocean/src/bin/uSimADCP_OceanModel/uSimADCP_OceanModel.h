// Copyright 2015 Stephanie Petillo (stephanie@gobysoft.org) & Toby Schneider (toby@gobysoft.org)
//                GobySoft, LLC
//                Massachusetts Institute of Technology
//
// Created: January 2015

#ifndef uSimADCP_OceanModelHeader
#define uSimADCP_OceanModelHeader

#include "goby/middleware/protobuf/frontseat.pb.h"
#include "goby/moos/goby_moos_app.h"

#include "goby/moos/moos_geodesy.h"
#include "lamss/lib_henrik_util/CLamssNetcdf.h"
#include "lamss/lib_henrik_util/CVectorUtils.h"
#include "lamss/lib_lamss_protobuf/adcp_profile.pb.h"
#include "uSimADCP_OceanModel_config.pb.h"

class SimADCP_OceanModel : public goby::moos::GobyMOOSApp
{
  public:
    static SimADCP_OceanModel* get_instance();
    static void delete_instance();

  private:
    SimADCP_OceanModel(SimADCP_OceanModelConfig& cfg);
    ~SimADCP_OceanModel();

    LamssNetCdf Lamss_UV;

    void loop(); // from goby::moos::GobyMOOSApp
    void slow_loop(double curr_time);

    void handle_nav_data(const CMOOSMsg& msg);
    void handle_lat_origin(const CMOOSMsg& msg);
    void handle_lon_origin(const CMOOSMsg& msg);

    bool got_nav_;
    goby::middleware::frontseat::protobuf::NodeStatus last_nav_;

    goby::moos::CMOOSGeodesy geodesy_;
    double lat_origin_;
    double lon_origin_;
    bool new_origin_;

    std::string filereader;
    std::string grabTime;

    SimADCP_OceanModelConfig& cfg_;
    static SimADCP_OceanModel* inst_;
    double last_slow_loop_t_;
    double moosapp_start_time_;
};

#endif
