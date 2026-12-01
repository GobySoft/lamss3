// Adapted to to use CLamssCTDGDEM class from uSimSoundVelocityMSEAS
// H. Schmidt, 2018.
// Copyright 2015 Stephanie Petillo (stephanie@gobysoft.org)
//                Toby Schneider (toby@gobysoft.org)
//                GobySoft, LLC
//                Massachusetts Institute of Technology
//
// Created: May 30, 2018
// Copyright 2018 Henrik Schmidt,
//                Massachusetts Institute of Technology

#include "uSVP_OceanModel.h"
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

SVP_OceanModel* SVP_OceanModel::inst_ = 0;

boost::shared_ptr<SVP_OceanModelConfig> master_cfg;

int main(int argc, char* argv[]) { return goby::moos::run<SVP_OceanModel>(argc, argv); }

SVP_OceanModel* SVP_OceanModel::get_instance()
{
    if (!inst_)
    {
        master_cfg.reset(new SVP_OceanModelConfig);
        inst_ = new SVP_OceanModel(*master_cfg);
    }
    return inst_;
}

void SVP_OceanModel::delete_instance() { delete inst_; }

SVP_OceanModel::SVP_OceanModel(SVP_OceanModelConfig& cfg)
    : goby::moos::GobyMOOSApp(&cfg),
      got_svp_request_(false),
      unix_time_(0),
      got_bathy_response_(false),
      bathy_req_sent_(false),
      busy(false),
      cfg_(cfg)
{
    set_ignore_stale(false);

    geodesy_.Initialise(cfg_.common().lat_origin(), cfg_.common().lon_origin());
    moosapp_start_time_ = MOOSTime();

    // Subscribe for MOOSvars
    subscribe("SVP_REQUEST", &SVP_OceanModel::handle_svp_req, this);
    subscribe("BATHY_RESPONSE", &SVP_OceanModel::handle_bathy_response, this);
    subscribe("LAMSS_ENVIRONMENT_UPDATE_IN", &SVP_OceanModel::handle_eof_update, this);
    subscribe("EOF_INTERNAL_WAVE", &SVP_OceanModel::handle_internal_wave, this);

    if (cfg_.nc_file_type() == SVP_OceanModelConfig::GDEM)
    {
        if (cfg_.data_type())
        {
            Lamss_T.initialize_gdem_nc(cfg_.gdem_temp_file(), cfg_.common().lat_origin(),
                                       cfg_.common().lon_origin(), MOOSTime(),
                                       cfg_.fixed_model_start_time());
            Lamss_S.initialize_gdem_nc(cfg_.gdem_sal_file(), cfg_.common().lat_origin(),
                                       cfg_.common().lon_origin(), MOOSTime(),
                                       cfg_.fixed_model_start_time());
        }
        else
        {
            Lamss_SVP.initialize_gdem_nc(cfg_.gdem_ssp_file(), cfg_.common().lat_origin(),
                                         cfg_.common().lon_origin(), MOOSTime(),
                                         cfg_.fixed_model_start_time());
        }
    }
    else if (cfg_.nc_file_type() == SVP_OceanModelConfig::HYCOM)
    {
        Lamss_SVP.initialize_hycom_nc(cfg_.hycom_ts_file(), "ts", cfg_.common().lat_origin(),
                                      cfg_.common().lon_origin(), MOOSTime(),
                                      cfg_.fixed_model_start_time());
    }
    else if (cfg_.nc_file_type() == SVP_OceanModelConfig::MSEAS)
    {
        glog.is(DEBUG1) && glog << "calling initialize_mseas_nc temp/sal" << std::endl;
        Lamss_SVP.initialize_mseas_nc(cfg_.mseas_file_path(), cfg_.common().lat_origin(),
                                      cfg_.common().lon_origin(), MOOSTime(),
                                      cfg_.fixed_model_start_time());
    }
    else if (cfg_.nc_file_type() == SVP_OceanModelConfig::EEOF)
    {
        Lamss_SVP.initialize_eof_nc(cfg_.eof_file_path());
        publish_eof_coefficients();
        internal_wave_active_ = false;
        // Internal wave
        if (cfg_.has_eof_internal_wave())
        {
            glog.is(DEBUG1) && glog << "Activating internal waves" << std::endl;
            activate_internal_wave(cfg_.eof_internal_wave());
        }
    }
    else
    {
        std::cout << "ERROR - Model File Type not implemented " << std::endl;
        exit(EXIT_FAILURE);
    }

    if (cfg_.initial_env().water_column_size())
    {
        dep_init.clear();
        for (int i = 0; i < cfg.initial_env().water_column_size(); i++)
        {
            dep_init.push_back(cfg.initial_env().water_column(0).sample(i).depth());
            svp_init.push_back(cfg.initial_env().water_column(0).sample(i).cp());
        }
    }

    if (cfg_.testing_mode())
    {
        //For testing, publish a SVP_REQUEST:
        netsim::SVP::protobuf::Request test_svp_request;
        std::string serialized_svp_request;
        test_svp_request.set_request_id(floor(MOOSTime()));
        test_svp_request.set_utc_time(MOOSTime());

        // pe_out_ts.nc
        // test_svp_request.set_source_lat(38.23251);
        // test_svp_request.set_source_lon(-70.20763);
        // test_svp_request.set_receiver_lat(39);
        // test_svp_request.set_receiver_lon(-71);
        // test_svp_request.set_delta_range(1000);
        // test_svp_request.set_delta_depth(100);

        // pe_out_ts.nc
        //test_svp_request.set_receiver_lat(39.265);
        //test_svp_request.set_receiver_lon(-71.118);
        //test_svp_request.set_source_lat(39.991);
        //test_svp_request.set_source_lon(-71.841);
        //test_svp_request.set_delta_range(1000);
        //test_svp_request.set_delta_depth(20);

        // MIT_sw06subsamAW_07may2013_geo_2006082800_2006082801_01h.nc
        test_svp_request.set_receiver_lat(38.66);
        test_svp_request.set_receiver_lon(-72.37);
        test_svp_request.set_source_lat(39.15);
        test_svp_request.set_source_lon(-72.92);
        test_svp_request.set_delta_range(1000);
        test_svp_request.set_delta_depth(20);

        serialize_for_moos(&serialized_svp_request, test_svp_request);
        //publish("SVP_REQUEST", serialized_svp_request);
    }
}

SVP_OceanModel::~SVP_OceanModel() {}

void SVP_OceanModel::loop()
{
    if (got_svp_request_)
    {
        std::vector<double> r_vec;
        std::vector<double> x_vec;
        std::vector<double> y_vec;
        //std::vector<double> bathy_vec;

        std::vector<double> lon_vec;
        std::vector<double> lat_vec;
        std::vector<double> depth_vec;

        // added by HS 2016-08-17 to fix indexing problem for subsequent calls
        Snd_Spd_vec_.clear();
        Temp_vec_.clear();
        Sal_vec_.clear();

        // Generate profile grids (x,y,lon,lat,depth,time_vec):

        // Calculate range points and line between source & receiver
        double src_rec_dist =
            sqrt((receiver_y_ - source_y_) * (receiver_y_ - source_y_) +
                 (receiver_x_ - source_x_) *
                     (receiver_x_ - source_x_)); //[m], distance btwn source & receiver
        int N_range_pts;
        if (src_rec_dist < delta_range_)
            N_range_pts = 0;
        else
            N_range_pts = ceil(src_rec_dist / delta_range_) + 1;

        double theta = atan2((receiver_y_ - source_y_), (receiver_x_ - source_x_));

        // Request bathy at (lat,lon) from iMseasBathy:
        if (!bathy_req_sent_)
        {
            glog.is(DEBUG1) && glog << "sending bathy_request, (theta, N_range_pts): ("
                                    << theta * 180 / 3.14 << "deg CCW from E, " << N_range_pts
                                    << ")" << std::endl;
            send_bathy_request(theta, N_range_pts);
            return;
        }

        // //For initial testing: ...
        // bathy = 1000;

        if (got_bathy_response_)
        {
            bathy_req_sent_ = false;

            // Build position vectors along source/receiver line for input to the GDEM data base

            if (cfg_.nc_file_type() == SVP_OceanModelConfig::GDEM)
            {
                build_position_vectors(theta, N_range_pts, r_vec, x_vec, y_vec, lat_vec, lon_vec,
                                       depth_vec);
                if (cfg_.data_type())
                { // if true, T/S input
                    glog.is(DEBUG1) && glog << "calling extract_ts_gdem" << std::endl;
                    extract_ts_gdem(r_vec, lat_vec, lon_vec, depth_vec, cfg_.month());
                }

                else
                { // if false, sound speed input
                    glog.is(DEBUG1) && glog << "calling extract_c_gdem" << std::endl;
                    extract_c_gdem(r_vec, lat_vec, lon_vec, depth_vec, cfg_.month());
                }
            }
            else if (cfg_.nc_file_type() == SVP_OceanModelConfig::HYCOM ||
                     cfg_.nc_file_type() == SVP_OceanModelConfig::MSEAS)
            {
                build_position_vectors(theta, N_range_pts, r_vec, x_vec, y_vec, lat_vec, lon_vec,
                                       depth_vec);
                glog.is(DEBUG1) && glog << "calling extract_c_hycom_mseas" << std::endl;
                extract_c_hycom_mseas(r_vec, lat_vec, lon_vec, depth_vec, MOOSTime());
            }
            else if (cfg_.nc_file_type() == SVP_OceanModelConfig::EEOF)
            {
                build_position_vectors(theta, N_range_pts, r_vec, x_vec, y_vec, lat_vec, lon_vec,
                                       depth_vec);
                glog.is(DEBUG1) && glog << "calling extract_c_eof" << std::endl;

                extract_c_eof(r_vec, lat_vec, lon_vec, depth_vec);
            }
            else
            {
                std::cout << "ERROR - Model File Type not implemented " << std::endl;
                exit(EXIT_FAILURE);
            }
            //now, sound speed has been extracted through either method. build and publish SVP response.

            // Build & publish SVP response
            netsim::SVP::protobuf::Response svp_response;
            build_publish_svp_response(r_vec, depth_vec, svp_response);

            if (cfg_.testing_mode())
            {
                netsim::protobuf::iBellhopRequest req;

                for (int k = 0, kend = svp_response.water_column().size(); k < kend; ++k)
                {
                    req.mutable_env()->add_water_column()->CopyFrom(svp_response.water_column(k));
                }
                req.set_request_number(request_id_);
                req.set_water_column_action(netsim::protobuf::iBellhopRequest::OVERWRITE);
                std::string serialized_bellhop_req;
                serialize_for_moos(&serialized_bellhop_req, req);
                publish("BELLHOP_REQUEST", serialized_bellhop_req);
            }

            got_bathy_response_ = false;
            got_svp_request_ = false;

        } //end if got_bathy_response_

    } //end if(got_svp_request_)
}

//////////////////////////
void SVP_OceanModel::handle_svp_req(const CMOOSMsg& msg)
{
    //SVP_REQUEST = "request_id=,utc_time=,source_lat=,source_lon=,receiver_lat=,receiver_lon=,delta_range=,delta_depth="

    netsim::SVP::protobuf::Request svp_request;
    parse_for_moos(msg.GetString(), &svp_request);

    glog.is(VERBOSE) && glog << "Received SVP_REQUEST " << svp_request.request_id() << std::endl;
    if (busy)
    {
        glog.is(VERBOSE) && glog << "Busy handling request " << request_id_ << std::endl;
        return;
    }

    if (!svp_request.IsInitialized())
        glog << "Got SVP Request missing required fields!" << std::endl;

    //  glog.is(DEBUG2) && glog << "Got SVP Request that is: " << svp_request.DebugString() << std::endl;
    got_svp_request_ = true;
    busy = true;

    // parse message
    request_id_ = svp_request.request_id();
    unix_time_ = svp_request.utc_time();
    source_lat_ = svp_request.source_lat();
    source_lon_ = svp_request.source_lon();
    receiver_lat_ = svp_request.receiver_lat();
    receiver_lon_ = svp_request.receiver_lon();
    delta_range_ = svp_request.delta_range();
    delta_depth_ = svp_request.delta_depth();

    // wait until next sample to aviod values of 0 on pHelmIvp startup
    if (unix_time_ == 0)
    {
        glog.is(DEBUG2) && glog << "SKIPPING: unix_time_ = " << unix_time_ << std::endl;
        return;
    }

    // Convert lon/lat to x/y!
    //convert source position to local UTM
    geodesy_.LatLong2LocalUTM(
        source_lat_, source_lon_, source_y_,
        source_x_); /*initializes to auv lat/lon as origin (0,0), if not set otherwise?*/
    //convert receiver position to local UTM
    geodesy_.LatLong2LocalUTM(
        receiver_lat_, receiver_lon_, receiver_y_,
        receiver_x_); /*initializes to auv lat/lon as origin (0,0), if not set otherwise?*/
}

//////////////////////////
void SVP_OceanModel::handle_bathy_response(const CMOOSMsg& msg)
{
    // BATHY_RESPONSE = "request_id=,bathy="

    netsim::SVP::protobuf::BathyResponse bathy_response;
    parse_for_moos(msg.GetString(), &bathy_response);

    glog.is(DEBUG1) && glog << "received BATHY_RESPONSE" << std::endl;
    if (!bathy_response.IsInitialized())
    {
        glog << "Got Bathy Response missing required fields!" << std::endl;
        return;
    }

    // parse message
    if (bathy_response.request_id() == request_id_)
    {
        bathy_vec_.resize(bathy_response.bathy().size());
        std::copy(bathy_response.bathy().begin(), bathy_response.bathy().end(), bathy_vec_.begin());
        got_bathy_response_ = true;
    }
}

//////////////////////////
void SVP_OceanModel::send_bathy_request(double theta, int N_range_pts)
{
    netsim::SVP::protobuf::BathyRequest bathy_request;
    bathy_request.set_request_id(request_id_);

    // extend ranges for better tloss graphics
    int num_ranges = N_range_pts;
    double delta_range_ext = delta_range_ * 5;
    num_ranges = floor(1.2 * N_range_pts);
    glog.is(DEBUG2) &&
        glog << "Bathy request: N_range_pts, num_ranges: " << N_range_pts << ", " << num_ranges
             << ", ranges: " << N_range_pts * delta_range_ << ","
             << N_range_pts * delta_range_ + (num_ranges - N_range_pts) * delta_range_ext
             << std::endl;
    for (int i = 0; i <= num_ranges; i++)
    { //loops over all range points

        // Convert range from source back to x/y position along the source/receiver line
        double r, x, y, lon, lat;
        if (i <= N_range_pts)
            r = i * delta_range_; //range to point on src-rec line, [m]
        else
            r = N_range_pts * delta_range_ + (i - N_range_pts) * delta_range_ext;

        x = r * cos(theta) + source_x_;
        y = r * sin(theta) + source_y_;

        // Convert x/y back to lat/lon
        geodesy_.UTM2LatLong(
            x, y, lat, lon); /*initializes to auv lat/lon as origin (0,0), if not set otherwise?*/

        // Publish Bathy_Request message for all range profiles
        // BATHY_REQUEST = "request_id=,lat=,lon="
        bathy_request.add_latitude(lat);
        bathy_request.add_longitude(lon);
        /*
	glog.is(DEBUG2) && glog << "bathy_request, adding lat,lon: "
	<< lat << "N , " << lon << "E." << std::endl;
      */
    } //end loop over range points

    std::string serialized_bathy_request;
    serialize_for_moos(&serialized_bathy_request, bathy_request);
    publish("BATHY_REQUEST", serialized_bathy_request);
    //  glog.is(DEBUG2) && glog << serialized_bathy_request << std::endl;
    glog.is(DEBUG1) && glog << "published BATHY_REQUEST, ranges: " << num_ranges << std::endl;
    bathy_req_sent_ = true;
}

//////////////////////////
void SVP_OceanModel::build_publish_svp_response(const std::vector<double>& r_vec,
                                                const std::vector<double>& depth_vec,
                                                netsim::SVP::protobuf::Response& svp_response)
{
    glog.is(VERBOSE) && glog << "Building SVP_RESPONSE " << request_id_ << std::endl;
    // Build SVP response
    std::vector<double> range;
    std::vector<double> bathy;
    range.clear();
    netsim::bellhop::protobuf::Environment::WaterColumn* water_column = 0;
    for (int i = 0, n = r_vec.size(), range_i = 0; i < n; i++)
    { //loop over ranges
        double current_range = r_vec.at(i);
        if (i == 0 || current_range != r_vec.at(i - 1))
        {
            range.push_back(r_vec.at(i));
            water_column = svp_response.add_water_column();
            water_column->set_range(r_vec.at(i));                  //fixed (for each profile)
            water_column->set_bathymetry(-bathy_vec_.at(range_i)); //fixed (for each profile)
            range_i++;
        }
        if (i > 0 && ((boost::math::isnan)(Snd_Spd_vec_.at(i)) || Snd_Spd_vec_.at(i) <= 0))
            Snd_Spd_vec_.at(i) = Snd_Spd_vec_.at(i - 1);
        netsim::bellhop::protobuf::Environment::WaterColumn::SSPSample& ss_sample =
            *(water_column->add_sample());
        ss_sample.set_cp(Snd_Spd_vec_.at(i));
        ss_sample.set_depth(depth_vec[i]);
    }

    // Write out bathy for tloss_display
    FILE* bathy_file;
    std::string path = "bathy_range.dat";
    if ((bathy_file = fopen(path.c_str(), "wb")) != NULL)
    {
        int blen = range.size();
        fwrite(&blen, sizeof(int), 1, bathy_file);
        for (int j = 0; j < range.size(); j++)
        {
            double r = range[j];
            double b = -bathy_vec_[j];
            fwrite(&r, sizeof(double), 1, bathy_file);
            fwrite(&b, sizeof(double), 1, bathy_file);
        }
    }
    fclose(bathy_file);

    //glog.is(DEBUG1) && glog << svp_response.DebugString() << std::endl;
    glog.is(VERBOSE) && glog << "Publishing SVP_RESPONSE " << request_id_ << std::endl;

    // Publish SVP_Response protobuf message for all range profiles
    // SVP_RESPONSE = "request_id=,sample(cp=,depth=),range_from_src=,bathy="

    svp_response.set_request_id(request_id_); //fixed for each request
    std::string serialized_svp_response;
    serialize_for_moos(&serialized_svp_response, svp_response);
    publish("SVP_RESPONSE", serialized_svp_response);

    busy = false;
}

//////////////////////////
void SVP_OceanModel::build_position_vectors(double theta, int N_range_pts,
                                            std::vector<double>& r_vec, std::vector<double>& x_vec,
                                            std::vector<double>& y_vec,
                                            std::vector<double>& lat_vec,
                                            std::vector<double>& lon_vec,
                                            std::vector<double>& depth_vec)
{
    // extend ranges for better tloss graphics
    int num_ranges = N_range_pts;
    double delta_range_ext = delta_range_ * 5;
    num_ranges = floor(1.2 * N_range_pts);
    if (num_ranges >= bathy_vec_.size())
        num_ranges = bathy_vec_.size() - 1;

    for (int i = 0; i <= num_ranges; i++)
    { //loops over all range points

        // Convert range from source back to x/y position along the source/receiver line
        double r, x, y, lon, lat;
        if (i <= N_range_pts)
            r = i * delta_range_; //range to point on src-rec line, [m]
        else
            r = N_range_pts * delta_range_ + (i - N_range_pts) * delta_range_ext;
        x = r * cos(theta) + source_x_;
        y = r * sin(theta) + source_y_;

        // Convert x/y back to lat/lon
        geodesy_.UTM2LatLong(
            x, y, lat, lon); /*initializes to auv lat/lon as origin (0,0), if not set otherwise?*/
        glog.is(DEBUG2) && glog << "(x,y,lat,lon): " << "(" << x << "," << y << "," << lat << ","
                                << lon << ")" << std::endl;

        // Build profile vectors over the full range of depth
        double max_depth = -bathy_vec_.at(i);
        int N_depth_pts = ceil(max_depth / delta_depth_);

        std::vector<double> dep;
        dep.clear();
        if (cfg_.depth_sampling_group_size() > 0)
        {
            double z_start = 0;
            bool done = false;
            for (int i_grp = 0; i_grp < cfg_.depth_sampling_group_size() && !done; i_grp++)
            {
                int n = floor((cfg_.depth_sampling_group(i_grp).max_depth() - z_start) /
                              cfg_.depth_sampling_group(i_grp).sampling());
                for (int k = 0; k < n && !done; k++)
                {
                    double z = z_start + k * cfg_.depth_sampling_group(i_grp).sampling();
                    if (z < max_depth)
                    {
                        dep.push_back(z);
                    }
                    else
                        done = true;
                }
                z_start = cfg_.depth_sampling_group(i_grp).max_depth();
            }
            dep.push_back(max_depth);
            N_depth_pts = dep.size();
        }
        else
        {
            for (int j = 0; j <= N_depth_pts; j++)
            { // loops over depth points
                if (j != N_depth_pts)
                    dep.push_back(j * delta_depth_);
                else
                    dep.push_back(-bathy_vec_.at(i));
            }
        }

        for (int j = 0; j < dep.size(); j++)
        { // loops over depth points
            r_vec.push_back(r);
            x_vec.push_back(x);
            y_vec.push_back(y);

            // Resize & Build octave-specific std::vector<double>s
            lat_vec.push_back(lat);
            lon_vec.push_back(lon);
            depth_vec.push_back(dep[j]);
        } //end loop over depth points
    } //end loop over range points
    //      glog.is(DEBUG2) && glog << "r_vec.size: " << r_vec.size();
}

//////////////////////////
void SVP_OceanModel::extract_c_gdem(const std::vector<double>& r_vec,
                                    const std::vector<double>& lat_vec,
                                    const std::vector<double>& lon_vec,
                                    const std::vector<double>& depth_vec, int month)
{
    // extract interpolated temperature and salinity from GDEM database
    // at the given range point along the src/rec line
    // First, identify the starting index for each range,
    // then extract SVP

    std::vector<int> r_indx;
    r_indx.clear();
    for (int i = 0, n = r_vec.size(), range_i = 0; i < n; i++)
    { //loop over ranges
        double current_range = r_vec.at(i);
        if (i == 0 || current_range != r_vec.at(i - 1))
        {
            r_indx.push_back(i);
            range_i++;
            ;
        }
    }
    int n_ranges = r_indx.size();
    r_indx.push_back(r_vec.size());
    for (int j = 0; j < n_ranges; j++)
    {
        std::vector<double> dep, svp;
        dep.clear();
        for (int i = r_indx[j]; i < r_indx[j + 1]; i++) dep.push_back(depth_vec[i]);
        svp = Lamss_SVP.get_gdem_profile(lat_vec[r_indx[j]], lon_vec[r_indx[j]], dep, month);
        // GDEM finishes at 1000 m depth. Below the LamssNetcdf class returns NaN
        // we replace by initial profile

        bool found_nan = false;
        std::vector<double> dep_buf, svp_buf;
        dep_buf.clear();
        for (int i = 0, n = dep.size(); i < n && !found_nan; ++i)
        {
            if ((boost::math::isnan)(svp.at(i)) || svp.at(i) < 0)
            {
                glog.is(DEBUG2) && glog << "Found NaN: range " << r_vec[r_indx[j]] << " depth "
                                        << dep[i] << std::endl;
                double corr;
                if (i == 0)
                    dep_buf.push_back(dep[i]);
                else
                    dep_buf.push_back(dep[i - 1]);

                for (int j = i; j < n; j++) dep_buf.push_back(dep[j]);
                vecUtils.interp(dep_init, svp_init, dep_buf, svp_buf);
                if (i == 0)
                    corr = 0;
                else
                    corr = svp[i - 1] - svp_buf[0];
                for (int j = i; j < n; j++) svp[j] = svp_buf[j - i + 1] + corr;
                found_nan = true;
            }
        }

        for (int i = 0, n = svp.size(); i < n; ++i)
        {
            if ((boost::math::isnan)(svp.at(i)))
                svp[i] = svp[i - 1];

            Snd_Spd_vec_.push_back(svp[i]);
        }
    }
}

void SVP_OceanModel::extract_ts_gdem(const std::vector<double>& r_vec,
                                     const std::vector<double>& lat_vec,
                                     const std::vector<double>& lon_vec,
                                     const std::vector<double>& depth_vec, int month)
{
    // extract interpolated temperature and salinity from GDEM database
    // at the given range point along the src/rec line
    // First, identify the starting index for each range,
    // then extract T,S at all depths and compute SVP
    std::vector<int> r_indx;
    r_indx.clear();
    for (int i = 0, n = r_vec.size(), range_i = 0; i < n; i++)
    { //loop over ranges
        double current_range = r_vec.at(i);
        if (i == 0 || current_range != r_vec.at(i - 1))
        {
            r_indx.push_back(i);
            range_i++;
            ;
        }
    }
    int n_ranges = r_indx.size();
    r_indx.push_back(r_vec.size());
    for (int j = 0; j < n_ranges; j++)
    {
        /*
      glog.is(DEBUG2) && glog << "extract range: " << r_vec.at(r_indx[j])
			      << ", depths: " << r_indx.at(j+1)-r_indx.at(j)
			      << std::endl;
      */
        std::vector<double> dep, temp, sal;
        dep.clear();
        for (int i = r_indx[j]; i < r_indx[j + 1]; i++) dep.push_back(depth_vec[i]);
        temp = Lamss_T.get_gdem_profile(lat_vec[r_indx[j]], lon_vec[r_indx[j]], dep, month);
        sal = Lamss_S.get_gdem_profile(lat_vec[r_indx[j]], lon_vec[r_indx[j]], dep, month);
        //glog.is(DEBUG2) && glog << "svp.size: " << svp.size() << std::endl;
        for (int i = 0, n = dep.size(); i < n; ++i)
        {
            // If below 1000 m extrapolate temp and salinity
            if ((boost::math::isnan)(temp.at(i)))
            {
                if (i > 1)
                {
                    temp[i] = temp[i - 1] + (temp[i - 1] - temp[i - 2]) * (dep[i] - dep[i - 1]) /
                                                (dep[i - 1] - dep[i - 2]);
                    sal[i] = sal[i - 1] + (sal[i - 1] - sal[i - 2]) * (dep[i] - dep[i - 1]) /
                                              (dep[i - 1] - dep[i - 2]);
                }
                else if (i > 0)
                {
                    temp[i] = temp[i - 1];
                    sal[i] = sal[i - 1];
                }
            }
            Temp_vec_.push_back(temp[i]);
            Sal_vec_.push_back(sal[i]);
            double c_val;

            c_val = boost::units::quantity<boost::units::si::velocity>(
                        goby::util::seawater::mackenzie_soundspeed(
                            Temp_vec_.back() *
                                boost::units::absolute<boost::units::celsius::temperature>(),
                            Sal_vec_.back(), dep[i] * boost::units::si::meters))
                        .value();
            //input units: [degC, non-dim, m]
            Snd_Spd_vec_.push_back(c_val);
        }
    }
}

void SVP_OceanModel::extract_c_hycom_mseas(const std::vector<double>& r_vec,
                                           const std::vector<double>& lat_vec,
                                           const std::vector<double>& lon_vec,
                                           const std::vector<double>& depth_vec, double curr_time)
{
    // extract interpolated temperature and salinity from GDEM database
    // at the given range point along the src/rec line
    // First, identify the starting index for each range,
    // then extract T,S at all depths and compute SVP
    std::vector<int> r_indx;
    r_indx.clear();
    for (int i = 0, n = r_vec.size(), range_i = 0; i < n; i++)
    { //loop over ranges
        double current_range = r_vec.at(i);
        if (i == 0 || current_range != r_vec.at(i - 1))
        {
            r_indx.push_back(i);
            range_i++;
            ;
        }
    }
    int n_ranges = r_indx.size();
    r_indx.push_back(r_vec.size());
    for (int j = 0; j < n_ranges; j++)
    {
        /*
      glog.is(DEBUG2) && glog << "extract range: " << r_vec.at(r_indx[j])
			      << ", depths: " << r_indx.at(j+1)-r_indx.at(j)
			      << std::endl;
      */
        std::vector<double> dep, temp, sal;
        dep.clear();
        for (int i = r_indx[j]; i < r_indx[j + 1]; i++) dep.push_back(depth_vec[i]);
        if (cfg_.nc_file_type() == SVP_OceanModelConfig::HYCOM)
            Lamss_SVP.get_hycom_profile(lat_vec[r_indx[j]], lon_vec[r_indx[j]], dep, curr_time,
                                        temp, sal);
        else if (cfg_.nc_file_type() == SVP_OceanModelConfig::MSEAS)
            Lamss_SVP.get_mseas_profile(lat_vec[r_indx[j]], lon_vec[r_indx[j]], dep, curr_time,
                                        temp, sal);
        //glog.is(DEBUG2) && glog << "svp.size: " << svp.size() << std::endl;
        for (int i = 0, n = dep.size(); i < n; ++i)
        {
            // If below 1000 m extrapolate temp and salinity
            if ((boost::math::isnan)(temp.at(i)))
            {
                if (i > 1)
                {
                    temp[i] = temp[i - 1] + (temp[i - 1] - temp[i - 2]) * (dep[i] - dep[i - 1]) /
                                                (dep[i - 1] - dep[i - 2]);
                    sal[i] = sal[i - 1] + (sal[i - 1] - sal[i - 2]) * (dep[i] - dep[i - 1]) /
                                              (dep[i - 1] - dep[i - 2]);
                }
                else if (i > 0)
                {
                    temp[i] = temp[i - 1];
                    sal[i] = sal[i - 1];
                }
            }
            Temp_vec_.push_back(temp[i]);
            Sal_vec_.push_back(sal[i]);
            double c_val;
            c_val = boost::units::quantity<boost::units::si::velocity>(
                        goby::util::seawater::mackenzie_soundspeed(
                            Temp_vec_.back() *
                                boost::units::absolute<boost::units::celsius::temperature>(),
                            Sal_vec_.back(), dep[i] * boost::units::si::meters))
                        .value();
            //input units: [degC, non-dim, m]
            Snd_Spd_vec_.push_back(c_val);
        }
    }
}

//////////////////////////
void SVP_OceanModel::extract_c_eof(const std::vector<double>& r_vec,
                                   const std::vector<double>& lat_vec,
                                   const std::vector<double>& lon_vec,
                                   const std::vector<double>& depth_vec)
{
    // extract interpolated sound speed from environmental EOF file
    // at the given range point along the src/rec line
    // First, identify the starting index for each range,
    // then extract SVP

    std::vector<int> r_indx;
    r_indx.clear();
    for (int i = 0, n = r_vec.size(), range_i = 0; i < n; i++)
    { //loop over ranges
        double current_range = r_vec.at(i);
        if (i == 0 || current_range != r_vec.at(i - 1))
        {
            r_indx.push_back(i);
            range_i++;
            ;
        }
    }
    int n_ranges = r_indx.size();
    r_indx.push_back(r_vec.size());
    for (int j = 0; j < n_ranges; j++)
    {
        std::vector<double> dep, svp;
        dep.clear();
        for (int i = r_indx[j]; i < r_indx[j + 1]; i++) dep.push_back(depth_vec[i]);

        // internal wave added

        double x, y;
        geodesy_.LatLong2LocalUTM(lat_vec[r_indx[j]], lon_vec[r_indx[j]], y, x);
        if (int_wave_eof_num_.size() > 0)
        {
            glog.is(DEBUG2) && glog << "extracting internal wave"
                                    << " coefs: " << int_wave_eof_num_.size() << std::endl;

            for (int k = 0; k < int_wave_eof_num_.size(); k++)
            {
                glog.is(DEBUG2) && glog << "num= " << int_wave_eof_num_[k];

                Lamss_SVP.internal_wave_eof_weight(int_wave_eof_num_[k] - 1, x, y, MOOSTime(),
                                                   int_wave_period_, int_wave_wavelength_,
                                                   int_wave_heading_, int_wave_eof_amp_fac_[k]);
                glog.is(DEBUG2) && glog << ", fac= " << int_wave_eof_amp_fac_[k] << std::endl;
            }
        }
        svp = Lamss_SVP.get_eof_profile(lat_vec[r_indx[j]], lon_vec[r_indx[j]], dep);

        bool found_nan = false;
        std::vector<double> dep_buf, svp_buf;
        dep_buf.clear();
        for (int i = 0, n = dep.size(); i < n && !found_nan; ++i)
        {
            if ((boost::math::isnan)(svp.at(i)) || svp.at(i) < 0)
            {
                glog.is(DEBUG2) && glog << "Found NaN: range " << r_vec[r_indx[j]] << " depth "
                                        << dep[i] << std::endl;
                double corr;
                if (i == 0)
                    dep_buf.push_back(dep[i]);
                else
                    dep_buf.push_back(dep[i - 1]);

                for (int j = i; j < n; j++) dep_buf.push_back(dep[j]);
                vecUtils.interp(dep_init, svp_init, dep_buf, svp_buf);
                if (i == 0)
                    corr = 0;
                else
                    corr = svp[i - 1] - svp_buf[0];
                for (int j = i; j < n; j++) svp[j] = svp_buf[j - i + 1] + corr;
                found_nan = true;
            }
        }

        for (int i = 0, n = svp.size(); i < n; ++i)
        {
            // If below 1000 m extrapolate temp and salinity
            if ((boost::math::isnan)(svp.at(i)))
            {
                if (i > 1)
                {
                    svp[i] = svp[i - 1] + (svp[i - 1] - svp[i - 2]) * (dep[i] - dep[i - 1]) /
                                              (dep[i - 1] - dep[i - 2]);
                }
                else if (i > 0)
                {
                    svp[i] = svp[i - 1];
                }
            }

            Snd_Spd_vec_.push_back(svp[i]);
        }
    }
}

//////////////////////////
void SVP_OceanModel::handle_eof_update(const CMOOSMsg& msg)
{
    //switched from EEOF::Update to more general LAMSS_ENVIRONMENT_UPDATE in lib_lamss_protobuf
    LAMSS_ENVIRONMENT_UPDATE eof_update;
    parse_for_moos(msg.GetString(), &eof_update);

    glog.is(DEBUG1) && glog << "received UPDATE_EOF_MSG" << std::endl;
    if (!eof_update.IsInitialized())
    {
        glog << "Got EOF Update missing required fields!" << std::endl;
        return;
    }

    if (cfg_.nc_file_type() == SVP_OceanModelConfig::EEOF)
    {
        //check to see that we are using EOF representation and that it has been initialized

        for (int i = 0; i < eof_update.eof_coef_size(); i++)
        {
            //now update the weights_vec_
            // Note: EOF numbering in update msg starts at 1
            bool handle_update = Lamss_SVP.handle_eof_weight_update_message(
                eof_update.eof_coef(i).num() - 1, eof_update.eof_coef(i).coef());
            if (!handle_update)
            {
                glog << "Unable to update EOF weight!" << std::endl;
            }
            else
            {
                glog << "Updated index: " << eof_update.eof_coef(i).num() - 1
                     << " with weight: " << eof_update.eof_coef(i).coef() << std::endl;
            }
        }
        publish_eof_coefficients();
        // Internal wave
        if (cfg_.has_eof_internal_wave())
        {
            glog.is(DEBUG1) && glog << "Activating internal waves" << std::endl;
            activate_internal_wave(cfg_.eof_internal_wave());
        }
    }
    else
    {
        glog << "Received EOF weight update but not setup for EOF file type!" << std::endl;
    }
}

void SVP_OceanModel::handle_internal_wave(const CMOOSMsg& msg)
{
    if (cfg_.nc_file_type() == SVP_OceanModelConfig::EEOF)
    {
        //switched from EEOF::Update to more general LAMSS_ENVIRONMENT_UPDATE in lib_lamss_protobuf
        netsim::SVP::protobuf::EOFInternalWave eof_internal_wave;
        parse_for_moos(msg.GetString(), &eof_internal_wave);
        activate_internal_wave(eof_internal_wave);
    }
    else
        glog << "Internal Wave simulation only in EEOF mode";
}

void SVP_OceanModel::activate_internal_wave(
    netsim::SVP::protobuf::EOFInternalWave eof_internal_wave)
{
    int_wave_period_ = eof_internal_wave.period();
    int_wave_wavelength_ = eof_internal_wave.wavelength();
    int_wave_heading_ = eof_internal_wave.heading();
    int_wave_eof_num_.resize(eof_internal_wave.eof_wave_size());
    int_wave_eof_amp_fac_.resize(eof_internal_wave.eof_wave_size());
    for (int i = 0; i < int_wave_eof_num_.size(); i++)
    {
        int_wave_eof_num_[i] = eof_internal_wave.eof_wave(i).num();
        int_wave_eof_amp_fac_[i] = eof_internal_wave.eof_wave(i).factor();
    }
    internal_wave_active_ = true;
    glog << "activating internal wave. coefs: " << int_wave_eof_num_.size()
         << " values: " << int_wave_eof_amp_fac_.size() << std::endl;
}
void SVP_OceanModel::publish_eof_coefficients()
{
    std::vector<double> w = Lamss_SVP.current_eof_weights();
    netsim::SVP::protobuf::EOFCoefficients eof_coefs;
    netsim::SVP::protobuf::EOFCoefficients::EOFWeight* eof_weight = 0;
    for (int i = 0; i < w.size(); i++)
    {
        eof_weight = eof_coefs.add_eof_weight();
        eof_weight->set_num(i + 1);
        eof_weight->set_value(w[i]);
    }
    std::string serialized_eof_coefs;
    serialize_for_moos(&serialized_eof_coefs, eof_coefs);
    publish("EOF_COEFFICIENTS", serialized_eof_coefs);
}
