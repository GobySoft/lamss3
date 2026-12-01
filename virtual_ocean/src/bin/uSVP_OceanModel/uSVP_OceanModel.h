// Copyright 2015-2026 GobySoft, LLC
// Copyright 2018-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef pSVP_OceanModel20150102H
#define pSVP_OceanModel20150102H

#include "goby/moos/goby_moos_app.h"
// Octave stuff for reading MSEAS NC files
//#include <octave/oct.h>
//#include <octave/octave.h>
//#include <octave/parse.h>
//#include <octave/toplev.h>

#include "goby/moos/moos_geodesy.h"
#include "lamss/core/environment_update.pb.h"
#include "lamss/core/henrik_util/CVectorUtils.h"
#include "lamss/virtual_ocean/henrik_util/CLamssNetcdf.h"
#include "netsim/acousticstoolbox/environment.h"
#include "netsim/acousticstoolbox/svp_request_response.pb.h"
#include "uSVP_OceanModel_config.pb.h"

using lamss::core::LAMSS_ENVIRONMENT_UPDATE;
using lamss::virtual_ocean::LamssNetCdf;
using lamss::virtual_ocean::SVP_OceanModelConfig;

class SVP_OceanModel : public goby::moos::GobyMOOSApp
{
  public:
    static SVP_OceanModel* get_instance();
    static void delete_instance();

  private:
    SVP_OceanModel(SVP_OceanModelConfig& cfg);
    ~SVP_OceanModel();

    LamssNetCdf Lamss_SVP;
    LamssNetCdf Lamss_T;
    LamssNetCdf Lamss_S;

    void loop(); // from goby::moos::GobyMOOSApp

    void handle_svp_req(const CMOOSMsg& msg);
    void handle_bathy_response(const CMOOSMsg& msg);
    void handle_eof_update(const CMOOSMsg& msg);
    void handle_internal_wave(const CMOOSMsg& msg);
    void send_bathy_request(double theta, int N_range_pts);
    void build_publish_svp_response(const std::vector<double>& r_vec,
                                    const std::vector<double>& depth_vec,
                                    netsim::SVP::protobuf::Response& svp_response);
    void build_position_vectors(double theta, int N_range_pts, std::vector<double>& r_vec,
                                std::vector<double>& x_vec, std::vector<double>& y_vec,
                                std::vector<double>& lat_vec, std::vector<double>& lon_vec,
                                std::vector<double>& depth_vec);
    //  void calculate_ss_vec(int TS_dim2, const Matrix& TS_output_values, const std::vector<double>& depth_vec, const std::vector<double>& r_vec);
    void extract_c_gdem(const std::vector<double>& r_vec, const std::vector<double>& lat_vec,
                        const std::vector<double>& lon_vec, const std::vector<double>& depth_vec,
                        int month);
    void extract_ts_gdem(const std::vector<double>& r_vec, const std::vector<double>& lat_vec,
                         const std::vector<double>& lon_vec, const std::vector<double>& depth_vec,
                         int month);
    //  HYCOM functions

    void extract_c_hycom_mseas(const std::vector<double>& r_vec, const std::vector<double>& lat_vec,
                               const std::vector<double>& lon_vec,
                               const std::vector<double>& depth_vec, double curr_time);
    // EEOF functions
    void extract_c_eof(const std::vector<double>& r_vec, const std::vector<double>& lat_vec,
                       const std::vector<double>& lon_vec, const std::vector<double>& depth_vec);
    void publish_eof_coefficients();
    void activate_internal_wave(netsim::SVP::protobuf::EOFInternalWave eof_internal_wave);
    double moosapp_start_time_;
    double time_shift_;

    bool busy;
    bool got_svp_request_;
    int request_id_;
    double unix_time_;
    double source_lat_, source_lon_, source_y_, source_x_;
    double receiver_lat_, receiver_lon_, receiver_y_, receiver_x_;
    double delta_range_;
    double delta_depth_;
    bool got_bathy_response_;
    std::vector<double> bathy_vec_;
    bool bathy_req_sent_;

    goby::moos::CMOOSGeodesy geodesy_;
    lamss::core::CmyVectorUtils vecUtils;
    double time_yr_;
    double time_mo_;
    double time_day_;
    double time_hr_;
    double time_min_;
    double time_sec_;

    std::vector<double> Temp_vec_;
    std::vector<double> Sal_vec_;
    std::vector<double> Snd_Spd_vec_;

    std::vector<double> dep_init;
    std::vector<double> svp_init;

    std::string filereader;
    std::string grabTime;

    // Internal wave  stuff
    bool internal_wave_active_;
    double int_wave_period_;
    double int_wave_wavelength_;
    double int_wave_heading_;
    std::vector<int> int_wave_eof_num_;
    std::vector<double> int_wave_eof_amp_fac_;

  private:
    SVP_OceanModelConfig& cfg_;
    static SVP_OceanModel* inst_;
};

#endif
