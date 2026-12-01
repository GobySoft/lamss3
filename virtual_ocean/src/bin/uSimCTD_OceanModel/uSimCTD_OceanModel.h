// Copyright 2015-2026 GobySoft, LLC
// Copyright 2018-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef uSimCTD_OceanModelHeader
#define uSimCTD_OceanModelHeader

#include "goby/middleware/protobuf/frontseat.pb.h"
#include "goby/moos/goby_moos_app.h"

// Octave stuff for reading MSEAS NC files
//#include <octave/oct.h>
//#include <octave/octave.h>
//#include <octave/parse.h>
//#include <octave/toplev.h>

#include "goby/moos/moos_geodesy.h"
#include "lamss/core/henrik_util/CVectorUtils.h"
#include "lamss/virtual_ocean/henrik_util/CLamssNetcdf.h"
#include "uSimCTD_OceanModel_config.pb.h"

using lamss::virtual_ocean::LamssNetCdf;
using lamss::virtual_ocean::SimCTD_OceanModelConfig;

class SimCTD_OceanModel : public goby::moos::GobyMOOSApp
{
  public:
    static SimCTD_OceanModel* get_instance();
    static void delete_instance();

  private:
    SimCTD_OceanModel(SimCTD_OceanModelConfig& cfg);
    ~SimCTD_OceanModel();

    LamssNetCdf Lamss_T;
    LamssNetCdf Lamss_S;
    LamssNetCdf Lamss_TS;

    void loop(); // from goby::moos::GobyMOOSApp
    void slow_loop(double curr_time);

    void handle_nav_data(const CMOOSMsg& msg);
    void handle_lat_origin(const CMOOSMsg& msg);
    void handle_lon_origin(const CMOOSMsg& msg);

    SimCTD_OceanModelConfig& cfg_;
    bool got_nav_;
    goby::middleware::frontseat::protobuf::NodeStatus last_nav_;

    goby::moos::CMOOSGeodesy geodesy_;
    double lat_origin_;
    double lon_origin_;
    bool new_origin_;

    std::string filereader;
    std::string grabTime;
    static SimCTD_OceanModel* inst_;
    double last_slow_loop_t_;
    double moosapp_start_time_;
};

#endif
