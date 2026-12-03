// Copyright 2017-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef SIMMODEMNETWORK_HEADER
#define SIMMODEMNETWORK_HEADER

#include "MBUtils.h"
#include "MOOS/libMOOS/MOOSLib.h"
#include "MOOS/libMOOS/Utils/MOOSUtils.h"
#include "SimModemNetwork_config.pb.h"
#include "goby/moos/goby_moos_app.h"
#include "goby/moos/modem_id_convert.h"
#include "goby/moos/moos_geodesy.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "netsim/acousticstoolbox/environment.h"
#include "netsim/acousticstoolbox/iBellhop_messages.pb.h"
#include "netsim/acousticstoolbox/svp_request_response.pb.h"
#include "netsim/messages/netsim.pb.h"
#include <lamss/core/henrik_util/CEigenRays.h>
#include <math.h>
#include <string>
#include <vector>

// from lib_henrik_util
#include <lamss/core/henrik_util/CTarget.h>
#include <lamss/core/henrik_util/str_num.h>

#include "lamss/core/henrik_util/CCovMat.h"
#include "lamss/core/henrik_util/CNoiseCovariance.h"
#include "lamss/core/henrik_util/CVectorUtils.h"
#include "lamss/core/henrik_util/Random.h"

using namespace std;
using namespace lamss::core;
using namespace lamss::virtual_ocean;

class CAcousticNode
{
  public:
    std::string name;
    bool ok_info;
    double utc;
    double x;
    double y;
    double depth;
    double heading;
    double speed;
    double pitch;
};

class CAcousticContact
{
  public:
    std::string ownship;
    std::string contact;
    bool ready;
    double last_request;
    double last_range;
    double last_rate;
    double last_rate_update;
    int bellhop_request_id;
    bool new_svp_requested;
    bool svp_ready;
    int svp_request_id;
    double last_svp_request;
    CEigenRayTable ray_table;
    netsim::SVP::protobuf::Response svp_response;
    double noise_level;
};

class SimModemNetwork : public goby::moos::GobyMOOSApp
{
  public:
    static void* driver_library_handle_;
    static SimModemNetwork* get_instance();

  private:
    SimModemNetwork(SimModemNetworkConfig& cfg);
    ~SimModemNetwork() {}

    // synchronous event
    void loop();
    void slow_loop(double curr_time);
    double slow_loop_period;

    // mail handlers

    void handle_lat_origin(const CMOOSMsg& msg);
    void handle_lon_origin(const CMOOSMsg& msg);
    void handle_transmit_test(const CMOOSMsg& msg);
    void handle_bellhop_response(const CMOOSMsg& msg);
    void handle_svp_response(const CMOOSMsg& msg);
    void handle_node_report(const CMOOSMsg& msg);
    void handle_netsim_nav_update(const netsim::protobuf::NavUpdate& nav);
    void handle_impulse_request(const CMOOSMsg& msg);
    void handle_performance_request(const CMOOSMsg& msg);
    void handle_ambient_nl_depth(const CMOOSMsg& msg);
    void handle_noise_vert_dir(const CMOOSMsg& msg);
    void handle_svp_info(const CMOOSMsg& msg);

    SimModemNetworkConfig& cfg_;
    double last_slow_loop_t_;

    static SimModemNetwork* inst_;

  protected:
    bool debug;
    bool debug2;

    // Goby converter for modem name/id
    goby::moos::ModemIdConvert converter;

    double lat_origin_;
    double lon_origin_;
    bool new_origin_;
    goby::moos::CMOOSGeodesy m_Geodesy;
    bool mseas_svp_updates;
    double mseas_update_interval;
    double svp_range_resolution;
    double svp_depth_resolution;
    std::vector<std::string> svp_requests;
    std::vector<double> svp_request_id;
    std::vector<std::string> bellhop_requests;
    bool svp_requested;
    double sound_speed;
    double acomms_frequency;
    std::string replica_path;
    CmyVectorUtils vecUtils;
    CRandom rand_gen;

    //---Declare variables that get their valies directly from the .moos file---
    // Time stam for each recorded file
    double timestamp;

    // Multi target expansion

    bool getAcousticContact(std::string os, std::string cn, CEigenRayTable& eig_table);
    std::string configured_node_name(const std::string& name);
    int findAcousticContact(std::string os, std::string cn);
    bool readyAcousticContact(std::string os, std::string cn);
    bool requestRayTrace(std::string os, std::string cn, double r_min, double r_max, int num_r,
                         double dep_min, double dep_max, int num_dep, double freq);
    bool requestSVPUpdate(std::string os, std::string cn);
    bool readyAcousticContactSVP(std::string os, std::string cn);
    bool putAcousticContactSVP(netsim::SVP::protobuf::Response svp_response);
    bool getAcousticContactSVP(std::string os, std::string cn,
                               netsim::SVP::protobuf::Response& svp_response);
    bool handleSVPResponse(const CMOOSMsg& msg);
    bool defineRayTracingBox(CAcousticContact& contact, double& r_min, double& r_max,
                             double& dep_min, double& dep_max, int& num_r, int& num_dep);
    bool getNodeInfo(std::string node_name, double& node_x, double& node_y, double& node_depth,
                     double& node_heading, double& node_speed);
    bool parseNoiseProfile(std::string noise_in, std::vector<double>& dom_nl,
                           std::vector<double>& noise_db);
    bool parseNoiseDirectionality(std::string noise_in, std::vector<double>& dom_nl,
                                  std::vector<double>& noise_db);
    double get_ambient_noise(double depth, vector<double> dom_nl, vector<double> noise_db);
    bool computeNoiseCovariance(double nl, double water_c, std::vector<double> array_x,
                                std::vector<double> array_y, std::vector<double> array_z);
    bool write_covmat_file(std::string filename, double nl_now);
    void create_cross_spectral_density();
    double predicted_MAE(double nl_here);
    double get_ssp_value(netsim::bellhop::protobuf::Environment::WaterColumn* water_column,
                         double depth);
    void compute_tl(CEigenRay eig, double& snr, double& mpp);
    bool compute_delay(CEigenRay eig, double& mean_delay, double& std_delay);
    double compute_MAE(int con);
    void test_performance_request();
    void banded_impulse_response(double center_frequency, double bandwidth,
                                 double sampling_frequency, int num_samples,
                                 std::vector<double>& sig);
    std::complex<double> conjg(std::complex<double> a);
    std::complex<double> cexp(std::complex<double> a);

    // Noise covariance stuff added 190605
    double noise_level;
    bool noise_profile;
    std::vector<double> depth_nl;
    std::vector<double> noise_db;
    bool noise_direct;
    std::vector<double> dom_noise_dir;
    std::vector<double> noise_dir_db;
    std::vector<double> noise_dir_theta;
    std::vector<double> noise_dir_power;
    // modem performance stuff
    std::vector<double> ranges;
    std::vector<double> depths;
    std::vector<double> ael_x, ael_y, ael_z;
    //
    double sampling_frequency;
    int nfft;
    double minimum_frequency;
    double maximum_frequency;
    int indx_first;
    int indx_last;
    bool ISOTROPIC;
    // noise covariances
    std::vector<CovMat> noise_covar;
    ComputeCovariance compCov;

    std::vector<CAcousticContact> acoustic_contacts;

    double start_time;

    std::vector<CAcousticNode> Nodes;

    int max_number_bounces;
    std::string arr_file_path;

    // ownship and contact navigation
    double ownship_x;
    double ownship_y;
    double ownship_depth;
    double ownship_heading;
    double ownship_pitch;
    double ownship_speed;

    double contact_x;
    double contact_y;
    double contact_depth;
    double contact_heading;
    double contact_pitch;
    double contact_speed;

    double depth_ref;
    double range_ref;
    double dip_ref;
    double p_ref;
    double tau_ref;
    bool turn_ref;
    double ph_shift_ref;
    double tl_est;
    double nl_prev;
    int icnt_rot;

    // Eigenrays
    CEigenRayTable eigenray_table;
    CEigenRay eig;

    // doubles to keep track of time
    double time_last;
    double file_interval_time;
    int frame_number;

    // --- Functions ---

    bool generate_eigenray_table(CAcousticContact& acoustic_contact);

    bool ray_arrivals(CEigenRay eig, std::vector<double> rcv_range, std::vector<double> rcv_depth,
                      std::vector<double>& cos_Src, std::vector<double>& cos_Rcv,
                      std::vector<std::vector<double>>& delays, std::vector<double>& amplitudes);

    void ray_doppler_vel(double v_S, double a_S, double e_S, double v_R, double a_R, double e_R,
                         double& vr_S, double& vr_R);
    void modem_ray_arrivals(CEigenRayTable eigenray_table, std::vector<std::vector<double>>& delay,
                            std::vector<double>& amplitude, std::vector<double>& doppler,
                            std::vector<double>& elevation, std::vector<int>& surface_bounces,
                            std::vector<int>& bottom_bounces, std::vector<double>& ael_x,
                            std::vector<double>& ael_y, std::vector<double>& ael_z);

    void array_locations(double nav_x, double nav_y, double nav_z, double nav_yaw, double nav_pitch,
                         std::vector<double> local_x, std::vector<double> local_y,
                         std::vector<double> local_z, std::vector<double>& ael_x,
                         std::vector<double>& ael_y, std::vector<double>& ael_z);

    // JPA stuff
    double mae_sampling_frequency;
    int mae_nfft;
    int num_array_elements;
    int h_lpf_length;
    int dsfactor;
    int fsr;
    int num_ff_tabs;
    int num_fb_tabs;
    int numacausalfftabs;
    int numcausalfftabs;
    std::vector<double> FreqVec;
    std::vector<std::complex<double>> h_lpf;
    std::vector<std::vector<std::complex<double>>> Rv_bbds;
    // array impulse response (Narray x num_samples)
    std::vector<std::vector<double>> ts;
    //
    int test_count;
};

#endif
