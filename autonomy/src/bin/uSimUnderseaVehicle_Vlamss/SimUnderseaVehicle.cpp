// Copyright 2022-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include "SimUnderseaVehicle.h"
#include "ACTable.h"
#include "MBUtils.h"
#include <iterator>
#include <thread>

using namespace std;
using NEWMAT::Matrix;

//---------------------------------------------------------
// Constructor

SimUnderseaVehicle::SimUnderseaVehicle()
{
    m_app_time_prev = MOOSTime();
    m_app_launch_t = MOOSTime();

    // TEMP - initializing a fake bathy response until we write the uSimBathy app
    m_latest_bathy.ref_x = 10;
    m_latest_bathy.ref_y = 20;
    m_latest_bathy.ref_alt = 1000;
    m_latest_bathy.B_x = 0.5;
    m_latest_bathy.B_y = -0.2;
}

//---------------------------------------------------------
// Destructor

SimUnderseaVehicle::~SimUnderseaVehicle() {}

//---------------------------------------------------------
// Procedure: OnNewMail

bool SimUnderseaVehicle::OnNewMail(MOOSMSG_LIST& NewMail)
{
    AppCastingMOOSApp::OnNewMail(NewMail);

    MOOSMSG_LIST::iterator p;

    for (p = NewMail.begin(); p != NewMail.end(); p++)
    {
        CMOOSMsg& msg = *p;
        string key = msg.GetKey();
        double dval = msg.GetDouble();
        string sval = msg.GetString();

        if (key == "ACTUATOR_DATA")
        {
            lamss::autonomy::hybrid_uuv::Sim raw_msg_;
            parse_for_moos(msg.GetString(), &raw_msg_);
            if (raw_msg_.has_act_data() &&
                static_cast<unsigned>(raw_msg_.platform_id()) == m_platform_id)
            {
                handle_actuator_data(raw_msg_.time(), raw_msg_.platform_id(), raw_msg_.act_data());
            }
        }
        // Ocean current response for the vehicle
        else if (key == "VECTORS_CURRENT_RESPONSE")
        {
            lamss::autonomy::hybrid_uuv::Sim raw_msg_;
            parse_for_moos(msg.GetString(), &raw_msg_);
            if (raw_msg_.has_current_response() &&
                static_cast<unsigned>(raw_msg_.platform_id()) == m_platform_id)
            {
                handle_current_response(raw_msg_.time(), raw_msg_.platform_id(),
                                        raw_msg_.current_response());
            }
        }
        else if (key == "CURRENT_X")
        {
            if (!std::isnan(dval))
            {
                m_current_xdot = dval; // east
            }
        }
        else if (key == "CURRENT_Y")
        {
            if (!std::isnan(dval))
            {
                m_current_ydot = dval; // north
            }
        }
        // Dynamic UTM support
        else if (key == "LAT_ORIGIN")
        {
            if (!std::isnan(dval))
            {
                m_lat_origin_new = dval;
                m_new_origin = true;
            }
        }
        else if (key == "LONG_ORIGIN")
        {
            if (!std::isnan(dval))
            {
                m_lon_origin_new = dval;
                m_new_origin = true;
            }
        }
        // For grounding
        else if (key == "BATHY_Z")
        {
            if (!std::isnan(dval))
            {
                // note: Bathy response input in uSimUnderseaVehicle is compatible for slopes in the seabed.
                //        But in Vlamss, we assume that the seabed is a flat surface.
                m_latest_bathy.ref_x = m_hull.x;
                m_latest_bathy.ref_y = m_hull.y;
                m_latest_bathy.ref_alt = -dval; // MOOS Z is positive up
                m_latest_bathy.A_xx = 0;
                m_latest_bathy.A_yy = 0;
                m_latest_bathy.B_x = 0;
                m_latest_bathy.B_y = 0;

                // m_latest_bathy.restitution_coe     = ; // As a template to update restitution coefficient
            }
        }

        // Runtime simulator re-initialialization related
        else if (key == "SIM_RESET_X")
        {
            if (!std::isnan(dval))
            {
                m_hull.x = dval;
            }
        }
        else if (key == "SIM_RESET_Y")
        {
            if (!std::isnan(dval))
            {
                m_hull.y = dval;
            }
        }
        else if (key == "SIM_RESET_DEPTH")
        {
            if (!std::isnan(dval))
            {
                m_hull.depth = dval;
            }
        }
        else if (key == "SIM_RESET_U")
        {
            if (!std::isnan(dval))
            {
                m_hull.u = dval;
            }
        }
        else if (key == "SIM_RESET_V")
        {
            if (!std::isnan(dval))
            {
                m_hull.v = dval;
            }
        }
        else if (key == "SIM_RESET_W")
        {
            if (!std::isnan(dval))
            {
                m_hull.w = dval;
            }
        }
        else if (key == "SIM_RESET_ROLL")
        { // SIM_RESET_ROLL should be in degrees
            if (!std::isnan(dval))
            {
                m_hull.roll = dval * M_PI / 180;
            }
        }
        else if (key == "SIM_RESET_PITCH")
        { // SIM_RESET_ROLL should be in degrees
            if (!std::isnan(dval))
            {
                m_hull.pitch = dval * M_PI / 180;
            }
        }
        else if (key == "SIM_RESET_HEADING")
        { // SIM_RESET_ROLL should be in degrees
            if (!std::isnan(dval))
            {
                m_hull.heading = dval;
            }
        }

        // if(key != "APPCAST_REQ") // handled by AppCastingMOOSApp
        //   reportRunWarning("Unhandled Mail: " + key);

        if (m_new_origin)
        {
            handle_utm_update();
            m_new_origin = false;
        }
    }

    return (true);
}

//---------------------------------------------------------
// Procedure: OnConnectToServer

bool SimUnderseaVehicle::OnConnectToServer()
{
    RegisterVariables();
    return (true);
}

//---------------------------------------------------------
// Procedure: Iterate()
//            happens AppTick times per second

bool SimUnderseaVehicle::Iterate()
{
    AppCastingMOOSApp::Iterate();
    // Do your thing here!

    // On startup
    // Compute hydrodynamic coefficients
    // Read actuator config from the library

    // Iterate -- threaded
    // Read and update dynamic external forces from the messages
    // Compute hydrostatic forces
    // Compute the total hydrodynamic forces
    // Compute velocity
    // Compute pose

    m_app_dt = MOOSTime() - m_app_time_prev;
    m_app_time_prev = MOOSTime();

    if (m_app_dt > 0.5)
        return (false);

    // Below step will boost the iterate frequency at startup so that the forces will quickly come to
    // an equilibrium state
    if (MOOSTime() - m_app_launch_t < m_startup_delay)
    {
        m_sim_freq = m_startup_thread_freq;
        m_bind_pose = true;
    }
    else
    {
        m_sim_freq = m_thread_freq;
        m_bind_pose = false;
    }

    // Let's ietrate the simulator at a higher frequency from last timestamp to current
    std::thread t1(&SimUnderseaVehicle::simulationIterateThread, this);
    t1.join();

    // TO DO
    // Publish ground truth
    publishGroundTruth();

    // Convert earth-fixed water current response to body-fixed
    convertCurrentRespose();

    // AppCastingMOOSApp::PostReport();
    return (true);
}

//---------------------------------------------------------
// Procedure: OnStartUp()
//            happens before connection is open

bool SimUnderseaVehicle::OnStartUp()
{
    AppCastingMOOSApp::OnStartUp();

    STRING_LIST sParams;
    m_MissionReader.EnableVerbatimQuoting(false);
    if (!m_MissionReader.GetConfiguration(GetAppName(), sParams))
        reportConfigWarning("No config block found for " + GetAppName());

    STRING_LIST::iterator p;
    for (p = sParams.begin(); p != sParams.end(); p++)
    {
        string orig = *p;
        string line = *p;
        string line_csv = *p;
        string param = tolower(biteStringX(line, '='));
        string param_csv = tolower(biteStringX(line_csv, ':'));
        string value = line;
        string value_csv = line_csv;

        bool handled = false;
        if (param == "is_cray")
        {
            handled = setBooleanOnString(m_is_cray, value);
        }
        else if (param == "platform_id")
        {
            handled = setUIntOnString(m_platform_id, value);
        }

        else if (param == "water_density")
        {
            handled = setDoubleOnString(m_rho, value);
        }
        else if (param == "ground_restitution_coefficient")
        {
            handled = setDoubleOnString(m_latest_bathy.restitution_coe, value);
        }
        else if (param == "normal_thread_frequency")
        {
            handled = setDoubleOnString(m_thread_freq, value);
        }
        else if (param == "startup_thread_frequency")
        {
            handled = setDoubleOnString(m_startup_thread_freq, value);
        }

        else if (param_csv == "hullform_profile")
        {
            handled = setHullformProfileConfig(tolower(value_csv));
        }

        else if (param_csv == "add_actuator")
        {
            handled = setAddActuatorConfig(tolower(value_csv));
        }
        else if (param == "log_path")
        {
            if (!strContainsWhite(value))
            {
                m_log_path = value;
                handled = true;
            }
        }
        else if (param == "log_name")
        {
            if (!strContainsWhite(value))
            {
                m_log_name = value;
                handled = true;
            }
        }
        else if (param == "plot_name")
        {
            if (!strContainsWhite(value))
            {
                m_plot_name = value;
                handled = true;
            }
        }
        else if (param == "vehicle_name")
        {
            if (!strContainsWhite(value))
            {
                m_veh_name = value;
                handled = true;
            }
        }
        else if (param == "log_name__time_sufix")
        {
            handled = setBooleanOnString(m_log_time_sufix, value);
        }
        else if (param == "umvs_bluefin_legacy_output_prefix")
        {
            if (!strContainsWhite(value))
            {
                m_legacy_prefix = value;
                handled = true;
            }
        }

        if (!handled)
            reportUnhandledConfigWarning(orig);
    }

    // Init Geodesy
    GeodesySetup();

    // Compute hydro coefficients
    computeHydroCoefficients();

    // Plot the vehicle config diagram
    // plotVehicleConfigSketch();

    // Increase the startup time delay if it is on time warp
    double warp = 1;
    if (m_MissionReader.GetValue("MOOSTimeWarp", warp))
    {
        m_startup_delay = m_startup_delay * warp;
    }

    m_app_time_prev = MOOSTime();
    m_app_launch_t = MOOSTime();

    RegisterVariables();
    return (true);
}

//---------------------------------------------------------
// Procedure: RegisterVariables

void SimUnderseaVehicle::RegisterVariables()
{
    Register("ACTUATOR_DATA", 0);
    Register("VECTORS_CURRENT_RESPONSE", 0);
    Register("LAT_ORIGIN", 0);
    Register("LONG_ORIGIN", 0);
    Register("CURRENT_X", 0);
    Register("CURRENT_Y", 0);
    Register("BATHY_Z", 0);

    // Runtime simulator re-initialialization related
    Register("SIM_RESET_X", 0);
    Register("SIM_RESET_Y", 0);
    Register("SIM_RESET_DEPTH", 0);
    Register("SIM_RESET_U", 0);
    Register("SIM_RESET_V", 0);
    Register("SIM_RESET_W", 0);
    Register("SIM_RESET_ROLL", 0);
    Register("SIM_RESET_PITCH", 0);
    Register("SIM_RESET_HEADING", 0);
}

//---------------------------------------------------------
// Procedure: Setup hullform profile config
bool SimUnderseaVehicle::setHullformProfileConfig(std::string value_csv)
{
    double dval = -1;
    string sval = "";
    if (MOOSValFromString(dval, value_csv, "mass"))
    {
        m_hull.mass = dval;
        m_hull.is_configed_mass = true;
    }
    if (MOOSValFromString(dval, value_csv, "buoyancy_kg"))
    {
        m_hull.buoyancy_kg = dval;
        m_hull.is_configed_buoyancy = true;
    }
    if (MOOSValFromString(dval, value_csv, "xg"))
    {
        m_hull.xg = dval;
        m_hull.is_configed_xg = true;
    }
    if (MOOSValFromString(dval, value_csv, "yg"))
    {
        m_hull.yg = dval;
        m_hull.is_configed_yg = true;
    }
    if (MOOSValFromString(dval, value_csv, "zg"))
    {
        m_hull.zg = dval;
        m_hull.is_configed_zg = true;
    }
    if (MOOSValFromString(dval, value_csv, "xb"))
    {
        m_hull.xb = dval;
        m_hull.is_configed_xb = true;
    }
    if (MOOSValFromString(dval, value_csv, "yb"))
    {
        m_hull.yb = dval;
        m_hull.is_configed_yb = true;
    }
    if (MOOSValFromString(dval, value_csv, "zb"))
    {
        m_hull.zb = dval;
        m_hull.is_configed_zb = true;
    }
    if (MOOSValFromString(dval, value_csv, "ixx"))
    {
        m_hull.Ixx = dval;
        m_hull.is_configed_Ixx = true;
    }
    if (MOOSValFromString(dval, value_csv, "iyy"))
    {
        m_hull.Iyy = dval;
        m_hull.is_configed_Iyy = true;
    }
    if (MOOSValFromString(dval, value_csv, "izz"))
    {
        m_hull.Izz = dval;
        m_hull.is_configed_Izz = true;
    }
    if (MOOSValFromString(dval, value_csv, "length"))
    {
        m_hull.length = dval;
        m_hull.is_configed_length = true;
    }
    if (MOOSValFromString(dval, value_csv, "diameter"))
    {
        m_hull.diam = dval;
        m_hull.is_configed_diam = true;
    }
    if (MOOSValFromString(dval, value_csv, "cb"))
    {
        m_hull.cb = dval;
        m_hull.is_configed_cb = true;
    }
    if (MOOSValFromString(dval, value_csv, "cd"))
    {
        m_hull.cd = dval;
        m_hull.is_configed_cd = true;
    }
    if (MOOSValFromString(dval, value_csv, "cd_res"))
    {
        m_hull.cd_res = dval;
        m_hull.is_configed_cd_res = true;
    }
    if (MOOSValFromString(dval, value_csv, "cd_axial"))
    {
        m_hull.cdo = dval;
        m_hull.is_configed_cdo = true;
    }
    if (MOOSValFromString(sval, value_csv, "profile"))
    {
        if (sval != "")
        {
            std::vector<PROFILE> profile_vec_;
            vector<string> svector = parseString(sval, '|');
            unsigned int i, vsize = svector.size();
            for (i = 0; i < vsize; i++)
            {
                string x = biteStringX(svector[i], ':');
                string Rx = svector[i];
                if (!isNumber(x) || !isNumber(Rx))
                    return (false);
                PROFILE profile_;
                profile_.x = atof(x.c_str());
                profile_.Rx = atof(Rx.c_str());
                profile_vec_.push_back(profile_);
            }
            m_hull.hullform_profile = profile_vec_;
            m_hull.is_configed_hullprofile = true;
        }
    }

    if (!m_hull.is_configed_length || !m_hull.is_configed_diam || !m_hull.is_configed_mass ||
        !m_hull.is_configed_buoyancy || !m_hull.is_configed_xg || !m_hull.is_configed_yg ||
        !m_hull.is_configed_zg || !m_hull.is_configed_xb || !m_hull.is_configed_yb ||
        !m_hull.is_configed_zb || !m_hull.is_configed_Ixx || !m_hull.is_configed_Iyy ||
        !m_hull.is_configed_Izz)
    {
        return false;
    }

    return (true);
}

//---------------------------------------------------------
// Procedure: Setup actuator config
bool SimUnderseaVehicle::setAddActuatorConfig(std::string value_csv)
{
    double dval = -1;
    string sval = "";
    int ival = -1;
    HULL_DYN appen_;
    if (MOOSValFromString(sval, value_csv, "name"))
    {
        appen_.hull_name = sval;
    }
    if (MOOSValFromString(sval, value_csv, "type"))
    {
        if (sval == "control_surface" || sval == "controlsurface")
            appen_.hulltype = HULL_DYN::CONTROL_SURFACE;
        else if (sval == "fixed_thruster" || sval == "thruster")
            appen_.hulltype = HULL_DYN::FIXED_THRUSTER;
        else if (sval == "actuated_hull")
            appen_.hulltype = HULL_DYN::ACTUATED_HULL;
        else if (sval == "buoyancy_engine")
            appen_.hulltype = HULL_DYN::BUOYANCY_ENGINE;
        else if (sval == "weight_shifter")
            appen_.hulltype = HULL_DYN::WEIGHT_SHIFTER;
        else
            appen_.hulltype = HULL_DYN::UNKNOWN;
    }
    if (MOOSValFromString(ival, value_csv, "index"))
        appen_.index = ival;
    if (MOOSValFromString(dval, value_csv, "orientation"))
        appen_.orint_deg = dval;
    if (MOOSValFromString(dval, value_csv, "mass"))
    {
        appen_.mass = dval;
        appen_.mass_cmd = dval;
    }
    if (MOOSValFromString(dval, value_csv, "buoyancy_kg"))
    {
        appen_.buoyancy_kg = dval;
        appen_.byncy_kg_cmd = dval;
        appen_.buoyancy_N_eff = dval * 9.81;
    }
    if (MOOSValFromString(dval, value_csv, "xg"))
    {
        appen_.xg = dval;
        appen_.xg_cmd = dval;
    }
    if (MOOSValFromString(dval, value_csv, "xb"))
    {
        appen_.xb = dval;
        appen_.xb_eff = dval;
    }
    if (MOOSValFromString(dval, value_csv, "yg"))
    {
        appen_.yg = dval;
        appen_.yg_cmd = dval;
    }
    if (MOOSValFromString(dval, value_csv, "yb"))
        appen_.yb = dval;
    if (MOOSValFromString(dval, value_csv, "zg"))
    {
        appen_.zg = dval;
        appen_.zg_cmd = dval;
    }
    if (MOOSValFromString(dval, value_csv, "zb"))
        appen_.zb = dval;
    if (MOOSValFromString(dval, value_csv, "surface_area"))
        appen_.srf_area = dval;
    if (MOOSValFromString(dval, value_csv, "surface_cl"))
    {
        appen_.srf_cl = dval;
        appen_.is_configured_srf_cl = true;
    }
    if (MOOSValFromString(dval, value_csv, "surface_ar"))
        appen_.ar = dval;
    if (MOOSValFromString(dval, value_csv, "surface_deltae"))
        appen_.delta_e = dval;
    if (MOOSValFromString(dval, value_csv, "xuudelta"))
    {
        appen_.XuuDelta = dval;
        appen_.is_configed_XuuDelta = true;
    }
    if (MOOSValFromString(dval, value_csv, "yuudelta"))
    {
        appen_.YuuDelta = dval;
        appen_.is_configed_YuuDelta = true;
    }
    if (MOOSValFromString(dval, value_csv, "zuudelta"))
    {
        appen_.ZuuDelta = dval;
        appen_.is_configed_ZuuDelta = true;
    }
    if (MOOSValFromString(dval, value_csv, "kuudelta"))
    {
        appen_.KuuDelta = dval;
        appen_.is_configed_KuuDelta = true;
    }
    if (MOOSValFromString(dval, value_csv, "muudelta"))
    {
        appen_.MuuDelta = dval;
        appen_.is_configed_MuuDelta = true;
    }
    if (MOOSValFromString(dval, value_csv, "nuudelta"))
    {
        appen_.NuuDelta = dval;
        appen_.is_configed_NuuDelta = true;
    }
    if (MOOSValFromString(dval, value_csv, "xprop"))
    {
        appen_.Xprop = dval;
        appen_.is_configed_Xprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "xpropsq"))
    {
        appen_.XpropSq = dval;
        appen_.is_configed_Xprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "yprop"))
    {
        appen_.Yprop = dval;
        appen_.is_configed_Yprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "ypropsq"))
    {
        appen_.YpropSq = dval;
        appen_.is_configed_Yprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "zprop"))
    {
        appen_.Zprop = dval;
        appen_.is_configed_Zprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "zpropsq"))
    {
        appen_.ZpropSq = dval;
        appen_.is_configed_Zprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "kprop"))
    {
        appen_.Kprop = dval;
        appen_.is_configed_Kprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "kpropsq"))
    {
        appen_.KpropSq = dval;
        appen_.is_configed_Kprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "mprop"))
    {
        appen_.Mprop = dval;
        appen_.is_configed_Mprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "mpropsq"))
    {
        appen_.MpropSq = dval;
        appen_.is_configed_Mprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "nprop"))
    {
        appen_.Nprop = dval;
        appen_.is_configed_Nprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "npropsq"))
    {
        appen_.NpropSq = dval;
        appen_.is_configed_Nprop = true;
    }
    if (MOOSValFromString(dval, value_csv, "taper_ratio"))
    {
        appen_.srf_taperR = dval;
        appen_.is_configed_srf_taperR = true;
    }
    if (MOOSValFromString(dval, value_csv, "cord_length"))
    {
        appen_.srf_cord = dval;
        appen_.is_configed_srf_cord = true;
    }
    if (MOOSValFromString(dval, value_csv, "max_angle_rate"))
    {
        appen_.angle_maxrate = dval;
    }
    if (MOOSValFromString(dval, value_csv, "max_rpm_rate"))
    {
        appen_.RPM_maxrate = dval;
    }
    if (MOOSValFromString(sval, value_csv, "is_deployed"))
    {
        bool success = false;
        success = setBooleanOnString(appen_.is_deployed, sval);
        if (!success)
        {
            reportConfigWarning("Invalid appendage state (is_deployed)");
            return false;
        }
    }

    if (appen_.hulltype == HULL_DYN::UNKNOWN || appen_.index == -1)
        return false;

    m_appendage.push_back(appen_);

    return (true);
}

//---------------------------------------------------------
// Procedure: GeodesySetup
bool SimUnderseaVehicle::GeodesySetup()
{
    std::cout << "Initializing Geodesy. " << std::endl;

    // Get Latitude Origin from .MOOS Mission File
    bool latOK = m_MissionReader.GetValue("LatOrigin", m_lat_origin);
    if (!latOK)
    {
        reportConfigWarning("Latitude origin missing in MOOS file.");
        return (false);
    }

    // Get Longitude Origin from .MOOS Mission File
    bool lonOK = m_MissionReader.GetValue("LongOrigin", m_lon_origin);
    if (!lonOK)
    {
        reportConfigWarning("Longitude origin missing in MOOS file.");
        return (false);
    }

    // Initialise CMOOSGeodesy object
    bool geoOK = m_geodesy.Initialise(m_lat_origin, m_lon_origin);
    if (!geoOK)
    {
        reportConfigWarning("CMOOSGeodesy::Initialise() failed. Invalid origin.");
        return (false);
    }
    std::cout << "Geodesy Initialized. " << std::endl;

    return (true);
}

//---------------------------------------------------------
// Compute hydrodynamic coefficients

bool SimUnderseaVehicle::computeHydroCoefficients()
{
    // Main hull
    double U = 1;

    // Initializing the effective buoyancy
    m_hull.buoyancy_N_eff = m_hull.buoyancy_kg * 9.81;
    m_hull.xb_eff = m_hull.xb;
    m_hull.x_sep = -0.3 * m_hull.length / 2 - m_hull.xg; // seperation distance

    // Assume drag coefficients if they are not configed
    if (!m_hull.is_configed_cd)
        m_hull.cd = 0.75;
    if (!m_hull.is_configed_cd_res)
        m_hull.cd_res = 0.008;
    if (!m_hull.is_configed_cdo)
        m_hull.cdo = 0.02;

    // Calculating hydrodynamic coefficients of control surfaces if required
    double fin_srfCd_y = 0;
    double fin_srfCd_y_Arm = 0;
    double fin_srfCd_y_ArmSq = 0;
    double fin_srfCd_y_ArmCu = 0;
    double fin_srfCd_z = 0;
    double fin_srfCd_z_Arm = 0;
    double fin_srfCd_z_ArmSq = 0;
    double fin_srfCd_z_ArmCu = 0;
    double fin_srfCdArmCu_roll = 0;
    double fin_srf_addedM = 0;
    // To alter body hydro coefficients due to fins
    double fin_y_Bf = 0;
    double fin_y_Bfxf = 0;
    double fin_y_BfxfSq = 0;
    double fin_z_Bf = 0;
    double fin_z_Bfxf = 0;
    double fin_z_BfxfSq = 0;
    // double fin_Ef     = 0;
    // double fin_Efxf   = 0;
    // double fin_EfxfSq = 0;

    for (int n = 0; n < static_cast<int>(m_appendage.size()); n++)
    {
        HULL_DYN* act_ = &m_appendage[n];

        // Check if the appendage is deployed or not
        if (act_->is_deployed)
        {
            // Is it a control surface, and are the coefficients not given?
            if (act_->hulltype == HULL_DYN::CONTROL_SURFACE && !act_->is_configed_XuuDelta &&
                !act_->is_configed_YuuDelta && !act_->is_configed_ZuuDelta &&
                !act_->is_configed_KuuDelta && !act_->is_configed_MuuDelta &&
                !act_->is_configed_NuuDelta)
            {
                // Is the surface lift coefficient given? If not, we need to calculate
                if (!act_->is_configured_srf_cl)
                {
                    // Let's calculate list coefficnet
                    double cl_1 = 1 / (2 * act_->delta_e * M_PI);
                    double cl_2 = 1 / (M_PI * act_->ar);
                    double cl_3 = 1 / (2 * M_PI * pow(act_->ar, 2));
                    act_->srf_cl = 1 / (cl_1 + cl_2 + cl_3);
                }

                // Let's calculate the coefficients
                double FuuDelta = -0.5 * m_rho * act_->srf_area * act_->srf_cl;
                act_->YuuDelta = FuuDelta * cos(act_->orint_deg * M_PI / 180);
                act_->ZuuDelta = FuuDelta * sin(act_->orint_deg * M_PI / 180);
                act_->MuuDelta = -FuuDelta * sin(act_->orint_deg * M_PI / 180) * act_->xg;
                act_->NuuDelta = FuuDelta * cos(act_->orint_deg * M_PI / 180) * act_->xg;

                // Total S_Area*cd_fin of control surfaces for cross-flow drag
                if (!act_->is_configed_srf_taperR)
                    act_->srf_taperR = 0.8;

                double cd_srf = 0.1 + 0.7 * act_->srf_taperR;
                fin_srfCd_y += (act_->srf_area * cos(act_->orint_deg * M_PI / 180)) * cd_srf;
                fin_srfCd_y_Arm +=
                    (act_->srf_area * cos(act_->orint_deg * M_PI / 180)) * cd_srf * act_->xg;
                fin_srfCd_y_ArmSq += (act_->srf_area * cos(act_->orint_deg * M_PI / 180)) * cd_srf *
                                     act_->xg * abs(act_->xg);
                fin_srfCd_y_ArmCu += (act_->srf_area * cos(act_->orint_deg * M_PI / 180)) * cd_srf *
                                     (pow(act_->xg, 3));
                fin_srfCd_z += (act_->srf_area * sin(act_->orint_deg * M_PI / 180)) * cd_srf;
                fin_srfCd_z_Arm +=
                    (act_->srf_area * sin(act_->orint_deg * M_PI / 180)) * cd_srf * act_->xg;
                fin_srfCd_z_ArmSq += (act_->srf_area * sin(act_->orint_deg * M_PI / 180)) * cd_srf *
                                     act_->xg * abs(act_->xg);
                fin_srfCd_z_ArmCu += (act_->srf_area * sin(act_->orint_deg * M_PI / 180)) * cd_srf *
                                     (pow(act_->xg, 3));

                double rollArm = sqrt(pow(act_->yg, 2) + pow(act_->zg, 2));
                fin_srfCdArmCu_roll += (act_->srf_area) * cd_srf * pow(rollArm, 3);
                fin_srf_addedM += pow(rollArm, 4) * act_->srf_cord;

                // To alter body hydro coefficients due to fins
                fin_y_Bf += FuuDelta * cos(act_->orint_deg * M_PI / 180);
                fin_y_Bfxf += FuuDelta * act_->xg * cos(act_->orint_deg * M_PI / 180);
                fin_y_BfxfSq +=
                    FuuDelta * act_->xg * (act_->xg) * cos(act_->orint_deg * M_PI / 180);
                fin_z_Bf += FuuDelta * sin(act_->orint_deg * M_PI / 180);
                fin_z_Bfxf += FuuDelta * act_->xg * sin(act_->orint_deg * M_PI / 180);
                fin_z_BfxfSq +=
                    FuuDelta * act_->xg * (act_->xg) * sin(act_->orint_deg * M_PI / 180);
            }
        }
        m_appendage[n] = *act_;
    }

    // PRESTERO -----------------------------------
    // Axial drag (Using Triantafyllou eq)
    double Sw = M_PI * m_hull.length * m_hull.diam;
    m_hull.Xuu = -0.5 * m_rho * Sw * m_hull.cd_res;

    // Total cross-flow drag
    if (!m_hull.is_configed_hullprofile)
    {
        // Profile is not given. So we calculate it using block coefficient (cb)
        double dx_hull = m_hull.length * m_hull.diam * m_hull.cb;

        m_hull.Yvv = -0.5 * m_rho * m_hull.cd * dx_hull - 0.5 * m_rho * fin_srfCd_y;
        m_hull.Zww = -0.5 * m_rho * m_hull.cd * dx_hull - 0.5 * m_rho * fin_srfCd_z;
        m_hull.Nvv = -0.5 * m_rho * m_hull.cd * dx_hull * m_hull.xg - 0.5 * m_rho * fin_srfCd_y_Arm;
        m_hull.Mww = 0.5 * m_rho * m_hull.cd * dx_hull * m_hull.xg + 0.5 * m_rho * fin_srfCd_z_Arm;
        m_hull.Yrr = -0.5 * m_rho * m_hull.cd * dx_hull * m_hull.xg * abs(m_hull.xg) -
                     0.5 * m_rho * fin_srfCd_y_ArmSq;
        m_hull.Zqq = 0.5 * m_rho * m_hull.cd * dx_hull * m_hull.xg * abs(m_hull.xg) +
                     0.5 * m_rho * fin_srfCd_z_ArmSq;
        m_hull.Nrr = -0.5 * m_rho * m_hull.cd * dx_hull * (pow(m_hull.length / 4, 3)) -
                     0.5 * m_rho * fin_srfCd_y_ArmCu;
        m_hull.Mqq = -0.5 * m_rho * m_hull.cd * dx_hull * (pow(m_hull.length / 4, 3)) -
                     0.5 * m_rho * fin_srfCd_z_ArmCu;
    }
    else
    {
        // We use the profile to estimate the cross-flow drags
        double profileArea = 0;
        double profileAreaArm = 0;
        double profileAreaArmSq = 0;
        double profileAreaArmCu = 0;
        double x_prev = 0;

        for (int n = 0; n < static_cast<int>(m_hull.hullform_profile.size()); n++)
        {
            PROFILE* profile = &m_hull.hullform_profile[n];
            if (n == 0)
                x_prev = profile->x;
            profileArea += 2 * (x_prev - profile->x) * profile->Rx;
            profileAreaArm += 2 * (x_prev - profile->x) * profile->Rx * profile->x;
            profileAreaArmSq +=
                2 * (x_prev - profile->x) * profile->Rx * profile->x * abs(profile->x);
            profileAreaArmCu += 2 * (x_prev - profile->x) * profile->Rx * (pow(profile->x, 3));
            x_prev = profile->x;
        }

        m_hull.Yvv = -0.5 * m_rho * m_hull.cd * profileArea - 0.5 * m_rho * fin_srfCd_y;
        m_hull.Zww = -0.5 * m_rho * m_hull.cd * profileArea - 0.5 * m_rho * fin_srfCd_z;
        m_hull.Nvv = -0.5 * m_rho * m_hull.cd * profileAreaArm - 0.5 * m_rho * fin_srfCd_y_Arm;
        m_hull.Mww = 0.5 * m_rho * m_hull.cd * profileAreaArm + 0.5 * m_rho * fin_srfCd_z_Arm;
        m_hull.Yrr = -0.5 * m_rho * m_hull.cd * profileAreaArmSq - 0.5 * m_rho * fin_srfCd_y_ArmSq;
        m_hull.Zqq = 0.5 * m_rho * m_hull.cd * profileAreaArmSq + 0.5 * m_rho * fin_srfCd_z_ArmSq;
        m_hull.Nrr = -0.5 * m_rho * m_hull.cd * profileAreaArmCu - 0.5 * m_rho * fin_srfCd_y_ArmCu;
        m_hull.Mqq = -0.5 * m_rho * m_hull.cd * profileAreaArmCu - 0.5 * m_rho * fin_srfCd_z_ArmCu;
    }

    // Rolling drag
    m_hull.Kpp = -0.5 * m_rho * fin_srfCdArmCu_roll;

    // Added mass - axial
    m_hull.Xudot = -2 * M_PI * m_rho * pow(m_hull.diam / 2, 3) / 3;

    // Added mass - cross-flow
    if (!m_hull.is_configed_hullprofile)
    {
        // Profile is not given. So we calculate it using block coefficient (cb)
        double m_a = (M_PI / 4) * pow(m_hull.diam, 2) * m_rho;

        m_hull.Yvdot = -m_hull.cb * m_hull.length * m_a;
        m_hull.Zwdot = m_hull.Yvdot;
        // Assuming the CoB and CoG coincide*
        m_hull.Yrdot = -m_hull.xg * m_hull.cb * m_hull.length * m_a;
        m_hull.Nvdot = m_hull.Yrdot;
        m_hull.Zqdot = -m_hull.Yrdot;
        m_hull.Mwdot = -m_hull.Yrdot;
        m_hull.Nrdot = -m_a * m_hull.length / 12;
        m_hull.Mqdot = m_hull.Nrdot;
    }
    else
    {
        double addedM_x = 0;
        double addedM_x_Arm = 0;
        double addedM_x_ArmSq = 0;
        double x_prev = 0;
        for (int n = 0; n < static_cast<int>(m_hull.hullform_profile.size()); n++)
        {
            PROFILE* profile = &m_hull.hullform_profile[n];
            if (n == 0)
                x_prev = profile->x;
            addedM_x += M_PI * m_rho * pow(profile->Rx, 2) * (x_prev - profile->x);
            addedM_x_Arm += M_PI * m_rho * pow(profile->Rx, 2) * (x_prev - profile->x) * profile->x;
            addedM_x_ArmSq += M_PI * m_rho * pow(profile->Rx, 2) * (x_prev - profile->x) *
                              profile->x * abs(profile->x);
            x_prev = profile->x;
        }

        m_hull.Yvdot = -addedM_x;
        m_hull.Zwdot = m_hull.Yvdot;
        m_hull.Mwdot = addedM_x_Arm;
        m_hull.Nvdot = -m_hull.Mwdot;
        m_hull.Yrdot = m_hull.Nvdot;
        m_hull.Zqdot = m_hull.Mwdot;
        m_hull.Mqdot = -addedM_x_ArmSq;
        m_hull.Nrdot = m_hull.Mqdot;

        // Added mass - rolling
        m_hull.Kpdot = fin_srf_addedM * m_rho / M_PI;
    }

    // Added mass - cross terms
    m_hull.Xwq = m_hull.Zwdot;
    m_hull.Xqq = m_hull.Zqdot;
    m_hull.Xvr = -m_hull.Yvdot;
    m_hull.Xrr = -m_hull.Yrdot;
    m_hull.Yur = m_hull.Xudot;
    m_hull.Ywp = -m_hull.Zwdot;
    m_hull.Ypq = -m_hull.Zqdot;

    m_hull.Zuq = -m_hull.Xudot;
    m_hull.Zvp = m_hull.Yvdot;
    m_hull.Zrp = m_hull.Yrdot;

    double Muwa = -(m_hull.Zwdot - m_hull.Xudot);
    m_hull.Mvp = -m_hull.Yrdot;
    m_hull.Mrp = (m_hull.Kpdot - m_hull.Nrdot);
    m_hull.Muq = -m_hull.Zqdot;

    double Nuva = (m_hull.Xudot - m_hull.Yvdot);
    m_hull.Nwp = m_hull.Zqdot;
    m_hull.Npq = -(m_hull.Kpdot - m_hull.Mqdot);
    m_hull.Nur = m_hull.Yrdot;

    // Body lift - Using the method given in Biomimm2022 paper instead of Prestetro

    // CALCULATING linear bare hull coefficients ---------------
    double m_a = (M_PI / 4) * pow(m_hull.diam, 2) * m_rho;
    // Velocity related linear coefficients. Using slender hull theory
    m_hull.Yv = -m_a * U;
    m_hull.Zw = m_hull.Yv;
    m_hull.Yr = -m_a * m_hull.x_sep * U;
    m_hull.Zq = m_hull.Yr;
    m_hull.Nv = -m_a * m_hull.x_sep * U + m_hull.Yvdot * U;
    m_hull.Mw = m_hull.Nv;
    m_hull.Nr = -m_a * pow(m_hull.x_sep, 2) * U;
    m_hull.Mq = m_hull.Nr;

    // Speed independent coefficients
    m_hull.Yuv = m_hull.Yv / U;
    m_hull.Zuw = m_hull.Zw / U;
    m_hull.Yur = (m_hull.Xudot + m_hull.Yr / U);
    m_hull.Zuq = (m_hull.Xudot + m_hull.Zq / U);
    m_hull.Nuv = (m_hull.Nv / U) + Nuva;
    m_hull.Muw = (m_hull.Mw / U) + Muwa;
    m_hull.Nur = (m_hull.Yrdot + m_hull.Nr / U);
    m_hull.Muq = (-m_hull.Zqdot + m_hull.Mq / U);

    // Altering the hull coefficients by adding fins coefficients
    m_hull.Yuv += fin_y_Bf;
    m_hull.Zuw += fin_z_Bf;
    m_hull.Yur += fin_y_Bfxf;
    m_hull.Zuq += fin_z_Bfxf;
    m_hull.Nuv += fin_y_Bfxf;
    m_hull.Muw += fin_z_Bfxf;
    m_hull.Nur += fin_y_BfxfSq;
    m_hull.Muq += fin_z_BfxfSq;

    // Log the hydro coefficient calculation summary
    logHydroSummary();

    return true;
    // TO DO
    // -----
    // Generalize for non-uniform hullforms; i.e. use the profiles for nose, hull and tail
    // Ability to add extra bodies
    // Write the final coefficients to a file as well?
}

//---------------------------------------------------------
// Procedure: simulationIterateThread

void SimUnderseaVehicle::simulationIterateThread()
{
    double sim_timesteps = m_app_dt * m_sim_freq;
    double DT = 1 / m_sim_freq;
    // std::cout<<"Simulation DT:   "<< DT << std::endl;

    for (int i = 1; i < sim_timesteps; i += 1)
    {
        // First we re-compute the buoyancy and COB, if the vehicle is on the surface
        computeDyn_nearSurfaceHydrostatics();

        // Compute grounding forces and moments
        computeDyn_grounding(DT);

        // Let's compute the hydrostatic forces and moments of hulls and actuators first
        computeDyn_hydrostatics();

        // Then compute hydrodynamic forces from sub hulls using previous poses and velocities
        computeDyn_appendageForces();

        // Compute hydrodynamics and resultant forces acting on the main hull. Then compute acceleration
        computeDyn_mainHullDynamics();

        // Increment the actuator positions towards command position, accounting for max rate
        incrementActuatorPosition(DT);

        // Integrate the acceleration vector and compute velocity
        computeVelocity(DT);

        // Integrate the velocity vector and compute pose
        computePose(DT);
    }
}

//---------------------------------------------------------
// Procedure: compute dynamics - near surface buoyancy distribution and hydrostatics

void SimUnderseaVehicle::computeDyn_nearSurfaceHydrostatics()
{
    // Updating the effective buoyancy. I.e. buoyancy change at surface

    // We only do this for the main hull
    double eff_buoy = m_hull.buoyancy_kg * 9.81;
    double eff_xb = m_hull.xb;
    // double eff_zb   = m_hull.zb;
    // We devide the hull into 10 sections length-wise, and compute the hydrostatics of each section
    int nmbr_of_seg = 10;
    for (int seg = 1; seg < nmbr_of_seg; seg++)
    {
        // use pitch and depth at COG to compute if the section is above the surface
        double seg_length = m_hull.length / nmbr_of_seg;
        double xgSeg_to_o = (m_hull.length / 2) - seg_length * (seg - 0.5);
        double xgSeg_to_xg =
            xgSeg_to_o - m_hull.xg; // dist from xg of the hull to xg of the section
        double depthSeg = m_hull.depth - xgSeg_to_xg * sin(m_hull.pitch); // depth at section's xg
        // the height of the hull section that is above the surface
        double inAirH = (m_hull.diam * 0.5 + m_hull.zg) - depthSeg;
        // Compute the volume above the surface
        double theta = 2 * acos((m_hull.diam * 0.5 - inAirH) / m_hull.diam * 0.5);

        double inAirAr = 0.0;
        if (inAirH >= 0 && inAirH < m_hull.diam * 0.5)
        {
            inAirAr = pow((m_hull.diam * 0.5), 2) * theta * 0.5 -
                      m_hull.diam * 0.5 * (m_hull.diam * 0.5 - inAirH) * sin(0.5 * theta);
        }
        else if (inAirH >= m_hull.diam * 0.5 && inAirH < m_hull.diam)
        {
            double alpha = (2 * M_PI - theta) * 0.5;
            inAirAr = pow((m_hull.diam * 0.5), 2) * theta * 0.5 +
                      m_hull.diam * 0.5 * (inAirH - m_hull.diam * 0.5) * sin(alpha);
        }
        else if (inAirH >= m_hull.diam)
        {
            inAirAr = M_PI * pow((m_hull.diam * 0.5), 2);
        }

        double inAirVol = inAirAr * seg_length;
        double buoy_loss = inAirVol * m_rho * 9.98;

        // now compute the new COB
        eff_xb = (eff_xb * eff_buoy - xgSeg_to_xg * buoy_loss) / (eff_buoy - buoy_loss);
        eff_buoy -= buoy_loss;

        // std::cout<<"------------------------------------"<<std::endl;
        // std::cout<<"Section: "<< seg << "  Buoy loss: " << inAirAr << " xg to xgSeg: " << xgSeg_to_xg
        //           << std::endl;
    }
    // Let's assign the effective buoyancy values
    if (eff_buoy < 0)
        eff_buoy = 0;
    m_hull.buoyancy_N_eff = eff_buoy;
    m_hull.xb_eff = eff_xb;
}

//---------------------------------------------------------
// Procedure: compute dynamics - near bottom weight distribution and hydrostatics

void SimUnderseaVehicle::computeDyn_grounding(double DT)
{
    // Using the reaction force from groundings, we update the effective weight and weight
    // distribution.

    // If the vehicle is well above the seabed, there is no need to waste computational power here
    double alt_below_veh_ori = computeAltitude(m_hull.x, m_hull.y, m_hull.depth);
    std::cout << "Altitude:   " << alt_below_veh_ori << std::endl;
    if (alt_below_veh_ori > 2 * m_hull.length)
        return;

    // We devide the hull into 10 sections length-wise, and compute the hydrostatics of each section
    int nmbr_of_seg = 10;
    std::vector<bool> is_seg_grounded;
    int grounded_seg_cnt = 0;
    [[maybe_unused]] bool is_grounded_fwd = false, is_grounded_aft = false;
    for (int seg = 0; seg < nmbr_of_seg; seg++)
    {
        // use roll, pitch and hdg to compute x, y and depth values at each section's bottom
        double seg_length = m_hull.length / nmbr_of_seg;
        double xgSeg_to_o = (m_hull.length / 2) - seg_length * (seg - 0.5);
        double xgSeg_to_xg =
            xgSeg_to_o - m_hull.xg; // dist from xg of the hull to xg of each section
        double zgSeg_to_zg = m_hull.zg;

        // calculate earth fixed x, y and depth at the bottom of the section
        double cgSeg_y =
            xgSeg_to_xg * cos(m_hull.heading) * cos(m_hull.pitch) +
            0.0 * (cos(m_hull.heading) * sin(m_hull.pitch) * sin(m_hull.roll) -
                   sin(m_hull.heading) * cos(m_hull.roll)) +
            zgSeg_to_zg * (sin(m_hull.heading) * sin(m_hull.roll) +
                           cos(m_hull.heading) * cos(m_hull.roll) * sin(m_hull.pitch)) +
            m_hull.y;

        double cgSeg_x = xgSeg_to_xg * sin(m_hull.heading) * cos(m_hull.pitch) +
                         0.0 * (cos(m_hull.heading) * cos(m_hull.roll) +
                                sin(m_hull.roll) * sin(m_hull.pitch) * sin(m_hull.heading)) +
                         zgSeg_to_zg * (sin(m_hull.pitch) * sin(m_hull.heading) * cos(m_hull.roll) -
                                        cos(m_hull.heading) * sin(m_hull.roll)) +
                         m_hull.x;

        double cgSeg_depth = -xgSeg_to_xg * sin(m_hull.pitch) +
                             0.0 * cos(m_hull.pitch) * sin(m_hull.roll) +
                             zgSeg_to_zg * cos(m_hull.pitch) * cos(m_hull.roll) + m_hull.depth;

        // Let's get the altitude at the bottom plane of the section
        double seg_alt = computeAltitude(cgSeg_x, cgSeg_y, cgSeg_depth);
        std::cout << "Seg:  " << seg << ".  Seg altitude:   " << seg_alt << std::endl;

        // Check if the section is grounded or not
        if (seg_alt < m_hull.diam / 2)
        {
            is_seg_grounded.push_back(true);
            grounded_seg_cnt += 1;
            if (xgSeg_to_xg > 0)
                is_grounded_fwd = true;
            else
                is_grounded_aft = true;
        }
        else
            is_seg_grounded.push_back(false);
    }

    // Ignore the rest if the vehicle is not grounded
    if (grounded_seg_cnt == 0)
        return;

    // Convert body-fixed forces to earth-fixed
    double hull_force_wo_gnd_East = 0, hull_force_wo_gnd_Nrth = 0, hull_force_wo_gnd_Down = 0;
    [[maybe_unused]] double hull_momnt_wo_gnd_M = m_hull.M - m_grounding_force.M;
    lamss::core::Body2NED(hull_force_wo_gnd_East, hull_force_wo_gnd_Nrth, hull_force_wo_gnd_Down,
                          m_hull.X - m_grounding_force.X, m_hull.Y - m_grounding_force.Y,
                          m_hull.Z - m_grounding_force.Z, m_hull.roll * 180 / M_PI,
                          m_hull.pitch * 180 / M_PI, m_hull.heading * 180 / M_PI);

    m_grounding_force.X = 0;
    m_grounding_force.Y = 0;
    m_grounding_force.Z = 0;
    m_grounding_force.K = 0;
    m_grounding_force.M = 0;
    m_grounding_force.N = 0;
    double impulse_linear_Nrth = 0, impulse_linear_East = 0, impulse_linear_Down = 0,
           impulse_angular_M = 0;
    double reactionF_Down = 0, reactionM_M = 0;

    for (int seg = 0; seg < nmbr_of_seg; seg++)
    {
        if (is_seg_grounded[seg] == true)
        {
            std::cout << "Grounded seg:   " << seg << std::endl;

            double seg_length = m_hull.length / nmbr_of_seg;
            double xgSeg_to_o = (m_hull.length / 2) - seg_length * (seg - 0.5);
            double xgSeg_to_xg = xgSeg_to_o - m_hull.xg;

            [[maybe_unused]] double impulseF_per_seg_Nrth = m_latest_bathy.restitution_coe *
                                                            (m_hull.ydot * m_hull.mass) /
                                                            (DT * grounded_seg_cnt); // m * delta(v)
            [[maybe_unused]] double impulseF_per_seg_East = m_latest_bathy.restitution_coe *
                                                            (m_hull.xdot * m_hull.mass) /
                                                            (DT * grounded_seg_cnt); // m * delta(v)
            double impulseF_per_seg_Down = m_latest_bathy.restitution_coe *
                                           (m_hull.ddot * m_hull.mass) /
                                           (DT * grounded_seg_cnt); // m * delta(v)
            [[maybe_unused]] double impulseM_per_seg_M =
                m_latest_bathy.restitution_coe * (m_hull.q * m_hull.mass) /
                (DT * grounded_seg_cnt); // I * delta(omega)

            double reactionF_per_seg_Down = hull_force_wo_gnd_Down / grounded_seg_cnt;

            // impulse_linear_Nrth  += -impulseF_per_seg_Nrth;
            // impulse_linear_East  += -impulseF_per_seg_East;
            if (m_hull.ddot > 0.0)
            {
                impulse_linear_Down += -impulseF_per_seg_Down;
                impulse_angular_M += impulseF_per_seg_Down * xgSeg_to_xg;
            }

            if (hull_force_wo_gnd_Down > 0)
            {
                reactionF_Down += -reactionF_per_seg_Down;
                // reactionM_M     +=  reactionF_per_seg_Down*xgSeg_to_xg;  // Get issues during liftoff
            }
        }
    }

    // if (is_grounded_fwd && m_hull.q<0){
    //   impulse_angular_M += (m_hull.q*m_hull.mass);
    // }
    // if (is_grounded_aft && m_hull.q>0){
    //   impulse_angular_M += (m_hull.q*m_hull.mass);
    // }
    //
    // if (is_grounded_fwd && hull_momnt_wo_gnd_M<0){
    //   reactionM_M += -hull_momnt_wo_gnd_M;
    // }
    // if (is_grounded_aft && hull_momnt_wo_gnd_M>0){
    //   reactionM_M += -hull_momnt_wo_gnd_M;
    // }

    double total_reaction_Nrth = impulse_linear_Nrth;
    double total_reaction_East = impulse_linear_East;
    double total_reaction_D = impulse_linear_Down + reactionF_Down;
    double total_reactionM_M = impulse_angular_M + reactionM_M;

    // Handling the friction force -------------------------
    // Seabed friction coefficeint data: https://www.orcina.com/webhelp/OrcaFlex/Content/html/Linetypes,Frictiondata.htm
    double friction_coe_static = 0.98;
    double friction_coe_dyn = 0.24;

    // Friction force
    double max_friction_Nrth = 0;
    double max_friction_East = 0;
    if (abs(m_hull.xdot) > 0 || abs(m_hull.ydot) > 0)
    {
        // using dynamic friction coefficient
        max_friction_Nrth = abs(total_reaction_D) * friction_coe_dyn;
        max_friction_East = abs(total_reaction_D) * friction_coe_dyn;
    }
    else
    {
        // Using static friction coefficient
        max_friction_Nrth = abs(total_reaction_D) * friction_coe_static;
        max_friction_East = abs(total_reaction_D) * friction_coe_static;
    }

    if (abs(hull_force_wo_gnd_East) > max_friction_East)
    {
        if (hull_force_wo_gnd_East > 0)
            total_reaction_East += -max_friction_East;
        else
            total_reaction_East += +max_friction_East;
    }
    else
    {
        total_reaction_East += -hull_force_wo_gnd_East;

        // Damping the speeds after landed
        lamss::core::NED2Body(m_hull.u, m_hull.v, m_hull.w, m_hull.xdot * 0.5, m_hull.ydot * 0.5,
                              m_hull.ddot * 0.5, m_hull.roll * 180 / M_PI,
                              m_hull.pitch * 180 / M_PI, m_hull.heading * 180 / M_PI);
        m_hull.p = m_hull.p * 0.5;
        m_hull.q = m_hull.q * 0.5;
        m_hull.r = m_hull.r * 0.5;
    }

    if (abs(hull_force_wo_gnd_Nrth) > max_friction_Nrth)
    {
        if (hull_force_wo_gnd_Nrth > 0)
            total_reaction_Nrth += -max_friction_Nrth;
        else
            total_reaction_Nrth += +max_friction_Nrth;
    }
    else
    {
        total_reaction_Nrth += -hull_force_wo_gnd_Nrth;

        // Damping the speeds after landed
        lamss::core::NED2Body(m_hull.u, m_hull.v, m_hull.w, m_hull.xdot * 0.5, m_hull.ydot * 0.5,
                              m_hull.ddot * 0.5, m_hull.roll * 180 / M_PI,
                              m_hull.pitch * 180 / M_PI, m_hull.heading * 180 / M_PI);
        m_hull.p = m_hull.p * 0.5;
        m_hull.q = m_hull.q * 0.5;
        m_hull.r = m_hull.r * 0.5;
    }
    // --------------------------------------------------------

    lamss::core::NED2Body(m_grounding_force.X, m_grounding_force.Y, m_grounding_force.Z,
                          total_reaction_East, total_reaction_Nrth, total_reaction_D,
                          m_hull.roll * 180 / M_PI, m_hull.pitch * 180 / M_PI,
                          m_hull.heading * 180 / M_PI);

    m_grounding_force.M = total_reactionM_M;

    std::cout << "Grounding Force N:   " << total_reaction_Nrth << std::endl;
    std::cout << "Grounding Force E:   " << total_reaction_East << std::endl;
    std::cout << "Grounding Force D:   " << total_reaction_D << std::endl;

    std::cout << "Grounding X:   " << m_grounding_force.X << std::endl;
    std::cout << "Grounding Y:   " << m_grounding_force.Y << std::endl;
    std::cout << "Grounding Z:   " << m_grounding_force.Z << std::endl;
    std::cout << "Grounding K:   " << m_grounding_force.K << std::endl;
    std::cout << "Grounding M:   " << m_grounding_force.M << std::endl;
    std::cout << "Grounding N:   " << m_grounding_force.N << std::endl;
}

//---------------------------------------------------------
// Procedure: compute dynamics - hydrostatics

void SimUnderseaVehicle::computeDyn_hydrostatics()
{
    // First calculate hydrostatics of the main hull
    SIXDOF_FORCE hs_main;

    double W_hull_ = m_hull.mass * 9.81;
    double B_hull_ = m_hull.buoyancy_N_eff;
    // std::cout<<"HS Weight:     "<< W_hull_ << std::endl;
    // std::cout<<"HS buoyancy_N_eff:   "<< B_hull_ << std::endl;

    // Computing the hydrostatic force vector
    hs_main.X = -(W_hull_ - B_hull_) * sin(m_hull.pitch);
    hs_main.Y = (W_hull_ - B_hull_) * cos(m_hull.pitch) * sin(m_hull.roll);
    hs_main.Z = (W_hull_ - B_hull_) * cos(m_hull.pitch) * cos(m_hull.roll);
    hs_main.K =
        -(m_hull.yg * W_hull_ - m_hull.yb * B_hull_) * cos(m_hull.pitch) * cos(m_hull.roll) -
        (m_hull.zg * W_hull_ - m_hull.zb * B_hull_) * cos(m_hull.pitch) * sin(m_hull.roll);
    hs_main.M =
        -(m_hull.zg * W_hull_ - m_hull.zb * B_hull_) * sin(m_hull.pitch) -
        (m_hull.xg * W_hull_ - m_hull.xb_eff * B_hull_) * cos(m_hull.pitch) * cos(m_hull.roll);
    hs_main.N =
        -(m_hull.xg * W_hull_ - m_hull.xb_eff * B_hull_) * cos(m_hull.pitch) * sin(m_hull.roll) -
        (m_hull.yg * W_hull_ - m_hull.yb * B_hull_) * sin(m_hull.pitch);

    // Calculate hydrostatics for each actuator
    SIXDOF_FORCE hs_appendage;
    for (int n = 0; n < static_cast<int>(m_appendage.size()); n++)
    {
        HULL_DYN* act_ = &m_appendage[n];

        double W_act_ = act_->mass * 9.81;
        double B_act_ = act_->buoyancy_N_eff;

        // Here we assume that CB and CG of actuators coinside
        double xg = act_->xg;
        double yg = act_->yg;
        double zg = act_->zg;
        double xb = act_->xb;
        double yb = act_->yb;
        double zb = act_->zb;

        // Assuming that the actuator pose is equal to vehicle pose
        hs_appendage.X += -1 * (W_act_ - B_act_) * sin(act_->pitch);
        hs_appendage.Y += (W_act_ - B_act_) * cos(act_->pitch) * sin(act_->roll);
        hs_appendage.Z += (W_act_ - B_act_) * cos(act_->pitch) * cos(act_->roll);
        hs_appendage.K += -1 * (yg * W_act_ - yb * B_act_) * cos(act_->pitch) * cos(act_->roll) -
                          (zg * W_act_ - zb * B_act_) * cos(act_->pitch) * sin(act_->roll);
        hs_appendage.M += -(zg * W_act_ - zb * B_act_) * sin(act_->pitch) -
                          (xg * W_act_ - xb * B_act_) * cos(act_->pitch) * cos(act_->roll);
        hs_appendage.N += -1 * (xg * W_act_ - xb * B_act_) * cos(act_->pitch) * sin(act_->roll) -
                          (yg * W_act_ - yb * B_act_) * sin(act_->pitch);
    }

    // Now let's calculate the total hydrostatic forces and moments
    m_hydrostatics.X = hs_main.X + hs_appendage.X;
    m_hydrostatics.Y = hs_main.Y + hs_appendage.Y;
    m_hydrostatics.Z = hs_main.Z + hs_appendage.Z;
    m_hydrostatics.K = hs_main.K + hs_appendage.K;
    m_hydrostatics.M = hs_main.M + hs_appendage.M;
    m_hydrostatics.N = hs_main.N + hs_appendage.N;

    // std::cout<<"HS X:   "<< m_hydrostatics.X << std::endl;
    // std::cout<<"HS Y:   "<< m_hydrostatics.Y << std::endl;
    // std::cout<<"HS Z:   "<< m_hydrostatics.Z << std::endl;
    // std::cout<<"HS K:   "<< m_hydrostatics.K << std::endl;
    // std::cout<<"HS M:   "<< m_hydrostatics.M << std::endl;
    // std::cout<<"HS N:   "<< m_hydrostatics.N << std::endl;
}

//---------------------------------------------------------
// Procedure: compute dynamics - sub hull dynamics

void SimUnderseaVehicle::computeDyn_appendageForces()
{
    // Let's compute forces acting on each sub hull
    for (int n = 0; n < static_cast<int>(m_appendage.size()); n++)
    {
        HULL_DYN* hull_ = &m_appendage[n];

        // Adding ocean current velocity
        // Calculating effective flow velocity (i.e. vehicle vel + current)
        hull_->u_eff = hull_->u - m_current_u;
        hull_->v_eff = hull_->v - m_current_v;
        hull_->w_eff = hull_->w - m_current_w;
        hull_->p_eff = hull_->p;
        hull_->q_eff = hull_->q;
        hull_->r_eff = hull_->r;

        // Check if the appendage is deployed or not
        if (hull_->is_deployed)
        {
            hull_->X = hull_->Xuu * hull_->u_eff * abs(hull_->u_eff) +
                       (hull_->Xwq - hull_->mass) * hull_->w_eff * hull_->q_eff +
                       (hull_->Xqq + hull_->mass * hull_->xg) * pow(hull_->q_eff, 2) +
                       (hull_->Xvr + hull_->mass) * hull_->v_eff * hull_->r_eff +
                       (hull_->Xrr + hull_->mass * hull_->xg) * pow(hull_->r_eff, 2) -
                       hull_->mass * hull_->yg * hull_->p_eff * hull_->q_eff -
                       hull_->mass * hull_->zg * hull_->p_eff * hull_->r_eff +
                       hull_->Xprop * hull_->RPM + hull_->XpropSq * pow(hull_->RPM, 2) +
                       hull_->XuuDelta * hull_->u_eff * abs(hull_->u_eff) * hull_->angle;

            hull_->Y = hull_->Yvv * hull_->v_eff * abs(hull_->v_eff) +
                       hull_->Yrr * hull_->r_eff * abs(hull_->r_eff) + hull_->Yr * hull_->r_eff +
                       hull_->mass * hull_->yg * pow(hull_->r_eff, 2) +
                       (hull_->Yur - hull_->mass) * hull_->u_eff * hull_->r_eff +
                       (hull_->Ywp + hull_->mass) * hull_->w_eff * hull_->p_eff +
                       (hull_->Ypq - hull_->mass * hull_->xg) * hull_->p_eff * hull_->q_eff +
                       hull_->Yuv * hull_->u_eff * hull_->v_eff +
                       hull_->mass * hull_->yg * pow(hull_->p_eff, 2) +
                       hull_->mass * hull_->zg * hull_->q_eff * hull_->r_eff +
                       hull_->Yprop * abs(hull_->RPM) + hull_->YpropSq * pow(hull_->RPM, 2) +
                       hull_->YuuDelta * hull_->u_eff * abs(hull_->u_eff) * hull_->angle;

            hull_->Z = hull_->Zww * hull_->w_eff * abs(hull_->w_eff) +
                       hull_->Zqq * hull_->q_eff * abs(hull_->q_eff) + hull_->Zq * hull_->q_eff +
                       (hull_->Zuq + hull_->mass) * hull_->u_eff * hull_->q_eff +
                       (hull_->Zvp - hull_->mass) * hull_->v_eff * hull_->p_eff +
                       (hull_->Zrp - hull_->mass * hull_->xg) * hull_->r_eff * hull_->p_eff +
                       hull_->Zuw * hull_->u_eff * hull_->w_eff +
                       hull_->mass * hull_->zg * (pow(hull_->p_eff, 2) + pow(hull_->q_eff, 2)) -
                       hull_->mass * hull_->yg * hull_->r_eff * hull_->q_eff +
                       hull_->Zprop * hull_->RPM + hull_->ZpropSq * pow(hull_->RPM, 2) +
                       hull_->ZuuDelta * hull_->u_eff * abs(hull_->u_eff) * hull_->angle;

            hull_->K = hull_->Kpp * hull_->p_eff * abs(hull_->p_eff) -
                       (hull_->Izz - hull_->Iyy) * hull_->q_eff * hull_->r_eff +
                       hull_->mass * (hull_->u_eff * hull_->q_eff - hull_->v_eff * hull_->p_eff) -
                       hull_->mass * hull_->zg *
                           (hull_->w_eff * hull_->p_eff - hull_->u_eff * hull_->r_eff) +
                       hull_->Kprop * hull_->RPM + hull_->KpropSq * pow(hull_->RPM, 2) +
                       hull_->KuuDelta * hull_->u_eff * abs(hull_->u_eff) * hull_->angle;

            hull_->M = hull_->Mww * hull_->w_eff * abs(hull_->w_eff) + hull_->Mw * hull_->w_eff +
                       hull_->Mqq * hull_->q_eff * abs(hull_->q_eff) + hull_->Mq * hull_->q_eff +
                       (hull_->Muq - hull_->mass * hull_->xg) * hull_->u_eff * hull_->q_eff +
                       (hull_->Mvp + hull_->mass * hull_->xg) * hull_->v_eff * hull_->p_eff +
                       (hull_->Mrp - (hull_->Ixx - hull_->Izz)) * hull_->r_eff * hull_->p_eff +
                       hull_->mass * hull_->zg *
                           (hull_->v_eff * hull_->r_eff - hull_->w_eff * hull_->q_eff) +
                       hull_->Muw * hull_->u_eff * hull_->w_eff + hull_->Mprop * hull_->RPM +
                       hull_->MpropSq * pow(hull_->RPM, 2) +
                       hull_->MuuDelta * hull_->u_eff * abs(hull_->u_eff) * hull_->angle;

            hull_->N = hull_->Nvv * hull_->v_eff * abs(hull_->v_eff) + hull_->Nv * hull_->v_eff +
                       hull_->Nrr * hull_->r_eff * abs(hull_->r_eff) + hull_->Nr * hull_->r_eff +
                       (hull_->Nur - hull_->mass * hull_->xg) * hull_->u_eff * hull_->r_eff +
                       (hull_->Nwp + hull_->mass * hull_->xg) * hull_->w_eff * hull_->p_eff +
                       (hull_->Npq - (hull_->Iyy - hull_->Ixx)) * hull_->p_eff * hull_->q_eff -
                       hull_->mass * hull_->yg *
                           (hull_->v_eff * hull_->r_eff - hull_->w_eff * hull_->q_eff) +
                       hull_->Nuv * hull_->u_eff * hull_->v_eff + hull_->Nprop * hull_->RPM +
                       hull_->NpropSq * pow(hull_->RPM, 2) +
                       hull_->NuuDelta * hull_->u_eff * abs(hull_->u_eff) * hull_->angle;

            m_appendage[n] = *hull_;
        }
    }
}

//---------------------------------------------------------
// Procedure: compute dynamics - main hull dynamics

void SimUnderseaVehicle::computeDyn_mainHullDynamics()
{
    SIXDOF_FORCE F_veh;
    // First add the total hydrostatics forces
    F_veh = m_hydrostatics;

    // Now let's add the actuator forces
    for (int n = 0; n < static_cast<int>(m_appendage.size()); n++)
    {
        HULL_DYN* act_ = &m_appendage[n];

        if (act_->hulltype == HULL_DYN::CONTROL_SURFACE)
        {
            F_veh.X += act_->X;
            F_veh.Y += act_->Y;
            F_veh.Z += act_->Z;
            F_veh.K += act_->K;
            F_veh.M += act_->M;
            F_veh.N += act_->N;
        }
        else
        {
            // act_->rel_heading = 0;
            // act_->rel_pitch = 0;
            // act_->rel_roll = 0;

            // TO DO - DOUBLE CHECK THIS. NOT SURE.
            // Converting from appendage to main hull body frame
            double X_mainhull_frame =
                act_->X * cos(act_->rel_heading) * cos(act_->rel_pitch) +
                act_->Y * (cos(act_->rel_heading) * sin(act_->rel_pitch) * sin(act_->rel_roll) -
                           sin(act_->rel_heading) * cos(act_->rel_roll)) +
                act_->Z * (sin(act_->rel_heading) * sin(act_->rel_roll) +
                           cos(act_->rel_heading) * cos(act_->rel_roll) * sin(act_->rel_pitch));

            double Y_mainhull_frame =
                act_->X * sin(act_->rel_heading) * cos(act_->rel_pitch) +
                act_->Y * (cos(act_->rel_heading) * cos(act_->rel_roll) +
                           sin(act_->rel_roll) * sin(act_->rel_pitch) * sin(act_->rel_heading)) +
                act_->Z * (sin(act_->rel_pitch) * sin(act_->rel_heading) * cos(act_->rel_roll) -
                           cos(act_->rel_heading) * sin(act_->rel_roll));

            double Z_mainhull_frame = -act_->X * sin(act_->rel_pitch) +
                                      act_->Y * cos(act_->rel_pitch) * sin(act_->rel_roll) +
                                      act_->Z * cos(act_->rel_pitch) * cos(act_->rel_roll);

            double K_mainhull_frame = act_->K +
                                      act_->M * sin(act_->rel_roll) * tan(act_->rel_pitch) +
                                      act_->N * cos(act_->rel_roll) * tan(act_->rel_pitch);

            double M_mainhull_frame = act_->M * cos(act_->rel_roll) - act_->N * sin(act_->rel_roll);

            double N_mainhull_frame = act_->M * sin(act_->rel_roll) / cos(act_->rel_pitch) +
                                      act_->N * cos(act_->rel_roll) / cos(act_->rel_pitch);

            // // TO DO -  double check the force and moment conversion

            F_veh.X += X_mainhull_frame + M_mainhull_frame * act_->zg - N_mainhull_frame * act_->yg;
            F_veh.Y += Y_mainhull_frame + K_mainhull_frame * act_->zg - N_mainhull_frame * act_->xg;
            F_veh.Z += Z_mainhull_frame + K_mainhull_frame * act_->yg - M_mainhull_frame * act_->xg;
            F_veh.K += K_mainhull_frame + Z_mainhull_frame * act_->yg - Y_mainhull_frame * act_->zg;
            F_veh.M += M_mainhull_frame - Z_mainhull_frame * act_->xg + X_mainhull_frame * act_->zg;
            F_veh.N += N_mainhull_frame - X_mainhull_frame * act_->yg + Y_mainhull_frame * act_->xg;
        }
    }

    // std::cout<<"Total sub hull X:   "<< F_veh.X << std::endl;
    // std::cout<<"Total sub hull Y:   "<< F_veh.Y << std::endl;
    // std::cout<<"Total sub hull Z:   "<< F_veh.Z << std::endl;
    // std::cout<<"Total sub hull K:   "<< F_veh.K << std::endl;
    // std::cout<<"Total sub hull M:   "<< F_veh.M << std::endl;
    // std::cout<<"Total sub hull N:   "<< F_veh.N << std::endl;

    // Add external forces if any
    // TO DO

    // Adding ocean current velocity
    // Calculating effective flow velocity (i.e. vehicle vel + current)
    m_hull.u_eff = m_hull.u - m_current_u;
    m_hull.v_eff = m_hull.v - m_current_v;
    m_hull.w_eff = m_hull.w - m_current_w;
    m_hull.p_eff = m_hull.p;
    m_hull.q_eff = m_hull.q;
    m_hull.r_eff = m_hull.r;

    // Now let's compute the hydrodynamic + other forces on the main hull
    m_hull.X = m_hull.Xuu * m_hull.u_eff * abs(m_hull.u_eff) +
               (m_hull.Xwq - m_hull.mass) * m_hull.w_eff * m_hull.q_eff +
               (m_hull.Xqq + m_hull.mass * m_hull.xg) * pow(m_hull.q_eff, 2) +
               (m_hull.Xvr + m_hull.mass) * m_hull.v_eff * m_hull.r_eff +
               (m_hull.Xrr + m_hull.mass * m_hull.xg) * pow(m_hull.r_eff, 2) -
               m_hull.mass * m_hull.yg * m_hull.p_eff * m_hull.q_eff -
               m_hull.mass * m_hull.zg * m_hull.p_eff * m_hull.r_eff + F_veh.X +
               m_grounding_force.X; //+ F_subHull.X;

    m_hull.Y = m_hull.Yvv * m_hull.v_eff * abs(m_hull.v_eff) +
               m_hull.Yrr * m_hull.r_eff * abs(m_hull.r_eff) + m_hull.Yr * m_hull.r_eff +
               m_hull.mass * m_hull.yg * pow(m_hull.r_eff, 2) +
               (m_hull.Yur - m_hull.mass) * m_hull.u_eff * m_hull.r_eff +
               (m_hull.Ywp + m_hull.mass) * m_hull.w_eff * m_hull.p_eff +
               (m_hull.Ypq - m_hull.mass * m_hull.xg) * m_hull.p_eff * m_hull.q_eff +
               m_hull.Yuv * m_hull.u_eff * m_hull.v_eff +
               m_hull.mass * m_hull.yg * pow(m_hull.p_eff, 2) +
               m_hull.mass * m_hull.zg * m_hull.q_eff * m_hull.r_eff + F_veh.Y +
               m_grounding_force.Y; //+ F_subHull.Y;

    m_hull.Z = m_hull.Zww * m_hull.w_eff * abs(m_hull.w_eff) +
               m_hull.Zqq * m_hull.q_eff * abs(m_hull.q_eff) + m_hull.Zq * m_hull.q_eff +
               (m_hull.Zuq + m_hull.mass) * m_hull.u_eff * m_hull.q_eff +
               (m_hull.Zvp - m_hull.mass) * m_hull.v_eff * m_hull.p_eff +
               (m_hull.Zrp - m_hull.mass * m_hull.xg) * m_hull.r_eff * m_hull.p_eff +
               m_hull.Zuw * m_hull.u_eff * m_hull.w_eff +
               m_hull.mass * m_hull.zg * (pow(m_hull.p_eff, 2) + pow(m_hull.q_eff, 2)) -
               m_hull.mass * m_hull.yg * m_hull.r_eff * m_hull.q_eff + F_veh.Z +
               m_grounding_force.Z; //+ F_subHull.Z;

    m_hull.K =
        m_hull.Kpp * m_hull.p_eff * abs(m_hull.p_eff) -
        (m_hull.Izz - m_hull.Iyy) * m_hull.q_eff * m_hull.r_eff +
        m_hull.mass * (m_hull.u_eff * m_hull.q_eff - m_hull.v_eff * m_hull.p_eff) -
        m_hull.mass * m_hull.zg * (m_hull.w_eff * m_hull.p_eff - m_hull.u_eff * m_hull.r_eff) +
        F_veh.K + m_grounding_force.K; //+ F_subHull.K;

    m_hull.M =
        m_hull.Mww * m_hull.w_eff * abs(m_hull.w_eff) + m_hull.Mw * m_hull.w_eff +
        m_hull.Mqq * m_hull.q_eff * abs(m_hull.q_eff) + m_hull.Mq * m_hull.q_eff +
        (m_hull.Muq - m_hull.mass * m_hull.xg) * m_hull.u_eff * m_hull.q_eff +
        (m_hull.Mvp + m_hull.mass * m_hull.xg) * m_hull.v_eff * m_hull.p_eff +
        (m_hull.Mrp - (m_hull.Ixx - m_hull.Izz)) * m_hull.r_eff * m_hull.p_eff +
        m_hull.mass * m_hull.zg * (m_hull.v_eff * m_hull.r_eff - m_hull.w_eff * m_hull.q_eff) +
        m_hull.Muw * m_hull.u_eff * m_hull.w_eff + F_veh.M + m_grounding_force.M; //+ F_subHull.M;

    m_hull.N =
        m_hull.Nvv * m_hull.v_eff * abs(m_hull.v_eff) + m_hull.Nv * m_hull.v_eff +
        m_hull.Nrr * m_hull.r_eff * abs(m_hull.r_eff) + m_hull.Nr * m_hull.r_eff +
        (m_hull.Nur - m_hull.mass * m_hull.xg) * m_hull.u_eff * m_hull.r_eff +
        (m_hull.Nwp + m_hull.mass * m_hull.xg) * m_hull.w_eff * m_hull.p_eff +
        (m_hull.Npq - (m_hull.Iyy - m_hull.Ixx)) * m_hull.p_eff * m_hull.q_eff -
        m_hull.mass * m_hull.yg * (m_hull.v_eff * m_hull.r_eff - m_hull.w_eff * m_hull.q_eff) +
        m_hull.Nuv * m_hull.u_eff * m_hull.v_eff + F_veh.N + m_grounding_force.N; //+ F_subHull.N;

    Matrix F_ext;
    F_ext.ReSize(6, 1);
    F_ext(1, 1) = m_hull.X;
    F_ext(2, 1) = m_hull.Y;
    F_ext(3, 1) = m_hull.Z;
    F_ext(4, 1) = m_hull.K;
    F_ext(5, 1) = m_hull.M;
    F_ext(6, 1) = m_hull.N;

    // Let's compute the acceleration vector
    Matrix M;
    M.ReSize(6, 6);
    M(1, 1) = (m_hull.mass - m_hull.Xudot);
    M(2, 1) = 0;
    M(3, 1) = 0;
    M(4, 1) = 0;
    M(5, 1) = m_hull.mass * m_hull.zg;
    M(6, 1) = -m_hull.mass * m_hull.yg;

    M(1, 2) = 0;
    M(2, 2) = m_hull.mass - m_hull.Yvdot;
    M(3, 2) = 0;
    M(4, 2) = -m_hull.mass * m_hull.zg;
    M(5, 2) = 0;
    M(6, 2) = m_hull.mass * m_hull.xg - m_hull.Nvdot;

    M(1, 3) = 0;
    M(2, 3) = 0;
    M(3, 3) = m_hull.mass - m_hull.Zwdot;
    M(4, 3) = m_hull.mass * m_hull.yg;
    M(5, 3) = -m_hull.mass * m_hull.xg - m_hull.Mwdot;
    M(6, 3) = 0;

    M(1, 4) = 0;
    M(2, 4) = -m_hull.mass * m_hull.zg;
    M(3, 4) = m_hull.mass * m_hull.yg;
    M(4, 4) = m_hull.Ixx - m_hull.Kpdot;
    M(5, 4) = 0;
    M(6, 4) = 0;

    M(1, 5) = m_hull.mass * m_hull.zg;
    M(2, 5) = 0;
    M(3, 5) = -m_hull.mass * m_hull.xg - m_hull.Zqdot;
    M(4, 5) = 0;
    M(5, 5) = m_hull.Iyy - m_hull.Mqdot;
    M(6, 5) = 0;

    M(1, 6) = -m_hull.mass * m_hull.yg;
    M(2, 6) = m_hull.mass * m_hull.xg - m_hull.Yrdot;
    M(3, 6) = 0;
    M(4, 6) = 0;
    M(5, 6) = 0;
    M(6, 6) = m_hull.Izz - m_hull.Nrdot;

    Matrix M_inv;
    M_inv.ReSize(6, 6);
    M_inv = M.i();

    Matrix Accel;
    Accel.ReSize(6, 1);

    Accel = M_inv * F_ext;

    m_hull.udot = Accel(1, 1);
    m_hull.vdot = Accel(2, 1);
    m_hull.wdot = Accel(3, 1);
    m_hull.pdot = Accel(4, 1);
    m_hull.qdot = Accel(5, 1);
    m_hull.rdot = Accel(6, 1);

    m_hull.udot = vclip(m_hull.udot, -0.5, 0.5);
    m_hull.vdot = vclip(m_hull.vdot, -0.5, 0.5);
    m_hull.wdot = vclip(m_hull.wdot, -0.5, 0.5);
    m_hull.pdot = vclip(m_hull.pdot, -0.5, 0.5);
    m_hull.qdot = vclip(m_hull.qdot, -0.5, 0.5);
    m_hull.rdot = vclip(m_hull.rdot, -0.5, 0.5);

    // std::cout<<"TOTAL X:   "<< F_veh.X << std::endl;
    // std::cout<<"TOTAL Y:   "<< F_veh.Y << std::endl;
    // std::cout<<"TOTAL Z:   "<< F_veh.Z << std::endl;
    // std::cout<<"TOTAL K:   "<< F_veh.K << std::endl;
    // std::cout<<"TOTAL M:   "<< F_veh.M << std::endl;
    // std::cout<<"TOTAL N:   "<< F_veh.N << std::endl;
}

//---------------------------------------------------------
// Procedure: Increment the actuator positions towards command position, accounting for max rate

void SimUnderseaVehicle::incrementActuatorPosition(double)
{
    for (int n = 0; n < static_cast<int>(m_appendage.size()); n++)
    {
        HULL_DYN* act_ = &m_appendage[n];

        // How many seconds has it been since the last increment
        double t_since_last = MOOSTime() - act_->last_incrmt_t;

        // Modeling servo reaction times of control surfaces
        double angle_diff = act_->angle_cmd - act_->angle;
        double max_angle_increment = act_->angle_maxrate * M_PI / 180 * t_since_last;
        if (abs(angle_diff) < max_angle_increment)
            act_->angle = act_->angle_cmd;
        else if (act_->angle_cmd > act_->angle)
            act_->angle += max_angle_increment;
        else
            act_->angle -= max_angle_increment;

        // Modeling thruster reaction times
        double rpm_diff = act_->RPM_cmd - act_->RPM;
        double max_rpm_increment = act_->RPM_maxrate * t_since_last;
        if (abs(rpm_diff) < max_rpm_increment)
            act_->RPM = act_->RPM_cmd;
        else if (act_->RPM_cmd > act_->RPM)
            act_->RPM += max_rpm_increment;
        else
            act_->RPM -= max_rpm_increment;

        // Modeling relative rolling motion of actuators
        double rel_roll_diff = act_->rel_roll_cmd - act_->rel_roll;
        double rel_roll_incrmt = act_->rel_roll_maxrate * t_since_last;
        if (abs(rel_roll_diff) < rel_roll_incrmt)
        {
            act_->rel_roll = act_->rel_roll_cmd;
            act_->actuated_p = 0;
        }
        else if (act_->rel_roll_cmd > act_->rel_roll)
        {
            act_->rel_roll += rel_roll_incrmt;
            act_->actuated_p = act_->rel_roll_maxrate;
        }
        else
        {
            act_->rel_roll -= rel_roll_incrmt;
            act_->actuated_p = -act_->rel_roll_maxrate;
        }

        // Modeling relative pitching motion of actuators
        double rel_pitch_diff = act_->rel_pitch_cmd - act_->rel_pitch;
        double rel_pitch_incrmt = act_->rel_pitch_maxrate * t_since_last;
        if (abs(rel_pitch_diff) < rel_pitch_incrmt)
        {
            act_->rel_pitch = act_->rel_pitch_cmd;
            act_->actuated_q = 0;
        }
        else if (act_->rel_pitch_cmd > act_->rel_pitch)
        {
            act_->rel_pitch += rel_pitch_incrmt;
            act_->actuated_q = act_->rel_pitch_maxrate;
        }
        else
        {
            act_->rel_pitch -= rel_pitch_incrmt;
            act_->actuated_q = -act_->rel_pitch_maxrate;
        }

        // Modeling the xg motion of actuators
        double xg_diff = act_->xg_cmd - act_->xg;
        double xg_incrmt = act_->xg_maxrate * t_since_last;
        if (abs(xg_diff) < xg_incrmt)
        {
            act_->xg = act_->xg_cmd;
            act_->xb = act_->xg;
            act_->actuated_u = 0;
        }
        else if (act_->xg_cmd > act_->xg)
        {
            act_->xg += xg_incrmt;
            act_->xb = act_->xg;
            act_->actuated_u = act_->xg_maxrate;
        }
        else
        {
            act_->xg -= xg_incrmt;
            act_->xb = act_->xg;
            act_->actuated_u = -act_->xg_maxrate;
        }

        // Modeling the yg motion of actuators
        double yg_diff = act_->yg_cmd - act_->yg;
        double yg_incrmt = act_->yg_maxrate * t_since_last;
        if (abs(yg_diff) < yg_incrmt)
        {
            act_->yg = act_->yg_cmd;
            act_->yb = act_->yg;
            act_->actuated_v = 0;
        }
        else if (act_->yg_cmd > act_->yg)
        {
            act_->yg += yg_incrmt;
            act_->yb = act_->yg;
            act_->actuated_v = act_->yg_maxrate;
        }
        else
        {
            act_->yg -= yg_incrmt;
            act_->yb = act_->yg;
            act_->actuated_v = -act_->yg_maxrate;
        }

        // Modeling the zg motion of actuators
        double zg_diff = act_->zg_cmd - act_->zg;
        double zg_incrmt = act_->zg_maxrate * t_since_last;
        if (abs(zg_diff) < zg_incrmt)
        {
            act_->zg = act_->zg_cmd;
            act_->zb = act_->zg;
            act_->actuated_w = 0;
        }
        else if (act_->zg_cmd > act_->zg)
        {
            act_->zg += zg_incrmt;
            act_->zb = act_->zg;
            act_->actuated_w = act_->zg_maxrate;
        }
        else
        {
            act_->zg -= zg_incrmt;
            act_->zb = act_->zg;
            act_->actuated_w = -act_->zg_maxrate;
        }
        // std::cout<<"Actuator vel w: " << act_->actuated_w << std::endl;
        // std::cout<<"Actuator vel p: " << act_->actuated_p << std::endl;
        // std::cout<<"Actuator vel q: " << act_->actuated_q << std::endl;

        // Modeling buoyancy engine mass change reaction time (i.e. pump reaction time)
        double mass_diff = act_->mass_cmd - act_->mass;
        double max_mass_increment = act_->mass_maxrate * t_since_last;
        if (abs(mass_diff) < max_mass_increment)
            act_->mass = act_->mass_cmd;
        else if (act_->mass_cmd > act_->mass)
            act_->mass += max_mass_increment;
        else
            act_->mass -= max_mass_increment;

        // Modeling buoyancy engine volume change reaction time (i.e. piston reaction time)
        double buoyncy_diff = act_->byncy_kg_cmd - act_->buoyancy_kg;
        double max_buoyncy_increment = act_->byncy_kg_maxrate * t_since_last;
        if (abs(buoyncy_diff) < max_mass_increment)
            act_->buoyancy_kg = act_->byncy_kg_cmd;
        else if (act_->byncy_kg_cmd > act_->buoyancy_kg)
            act_->buoyancy_kg += max_buoyncy_increment;
        else
            act_->buoyancy_kg -= max_buoyncy_increment;

        act_->last_incrmt_t = MOOSTime();
        act_->buoyancy_N_eff = act_->buoyancy_kg * 9.81;
    }
}

//---------------------------------------------------------
// Procedure: compute velocity (numerical integrator)

void SimUnderseaVehicle::computeVelocity(double DT)
{
    // Integrating to compute the velocity
    m_hull.u += m_hull.udot * DT;
    m_hull.v += m_hull.vdot * DT;
    m_hull.w += m_hull.wdot * DT;
    m_hull.p += m_hull.pdot * DT;
    m_hull.q += m_hull.qdot * DT;
    m_hull.r += m_hull.rdot * DT;

    m_hull.u = vclip(m_hull.u, -10, 10);
    m_hull.v = vclip(m_hull.v, -10, 10);
    m_hull.w = vclip(m_hull.w, -10, 10);
    m_hull.p = vclip(m_hull.p, -10, 10);
    m_hull.q = vclip(m_hull.q, -10, 10);
    m_hull.r = vclip(m_hull.r, -10, 10);

    // m_hull.w = 0;   m_hull.w_eff = 0;
    // m_hull.p = 0;   m_hull.p_eff = 0;
    // m_hull.q = 0;   m_hull.q_eff = 0;

    m_hull.u_eff = m_hull.u;
    m_hull.v_eff = m_hull.v;
    m_hull.w_eff = m_hull.w;
    m_hull.p_eff = m_hull.p;
    m_hull.q_eff = m_hull.q;
    m_hull.r_eff = m_hull.r;

    // Propagating main hull velocity to actuators
    // TO DO - compute and include independant velocities of actuators as well
    for (int n = 0; n < static_cast<int>(m_appendage.size()); n++)
    {
        HULL_DYN* act_ = &m_appendage[n];

        // Converting the velocity from main hull to appendage frame
        [[maybe_unused]] double u_appn_frme =
            m_hull.u * cos(act_->rel_heading) * cos(act_->rel_pitch) +
            m_hull.v * (cos(act_->rel_heading) * sin(act_->rel_pitch) * sin(act_->rel_roll) -
                        sin(act_->rel_heading) * cos(act_->rel_roll)) +
            m_hull.w * (sin(act_->rel_heading) * sin(act_->rel_roll) +
                        cos(act_->rel_heading) * cos(act_->rel_roll) * sin(act_->rel_pitch));

        [[maybe_unused]] double v_appn_frme =
            m_hull.u * sin(act_->rel_heading) * cos(act_->rel_pitch) +
            m_hull.v * (cos(act_->rel_heading) * cos(act_->rel_roll) +
                        sin(act_->rel_roll) * sin(act_->rel_pitch) * sin(act_->rel_heading)) +
            m_hull.w * (sin(act_->rel_pitch) * sin(act_->rel_heading) * cos(act_->rel_roll) -
                        cos(act_->rel_heading) * sin(act_->rel_roll));

        [[maybe_unused]] double w_appn_frme =
            -m_hull.u * sin(act_->rel_pitch) +
            m_hull.v * cos(act_->rel_pitch) * sin(act_->rel_roll) +
            m_hull.w * cos(act_->rel_pitch) * cos(act_->rel_roll);

        [[maybe_unused]] double p_appn_frme =
            m_hull.p + m_hull.q * sin(act_->rel_roll) * tan(act_->rel_pitch) +
            m_hull.r * cos(act_->rel_roll) * tan(act_->rel_pitch);
        [[maybe_unused]] double q_appn_frme =
            m_hull.q * cos(act_->rel_roll) - m_hull.r * sin(act_->rel_roll);
        [[maybe_unused]] double r_appn_frme =
            m_hull.q * sin(act_->rel_roll) / cos(act_->rel_pitch) +
            m_hull.r * cos(act_->rel_roll) / cos(act_->rel_pitch);

        // act_->u = u_appn_frme + q_appn_frme*act_->zg - r_appn_frme*act_->yg;
        // act_->v = v_appn_frme - p_appn_frme*act_->zg + r_appn_frme*act_->xg;
        // act_->w = w_appn_frme + p_appn_frme*act_->yg - q_appn_frme*act_->xg;
        // act_->p = p_appn_frme ;//+ w_appn_frme*act_->yg - v_appn_frme*act_->zg;
        // act_->q = q_appn_frme ;//+ w_appn_frme*act_->xg + u_appn_frme*act_->zg;
        // act_->r = r_appn_frme ;//+ u_appn_frme*act_->yg + v_appn_frme*act_->xg;

        act_->u = m_hull.u + m_hull.q * act_->zg - m_hull.r * act_->yg;
        act_->v = m_hull.v - m_hull.p * act_->zg + m_hull.r * act_->xg;
        act_->w = m_hull.w + m_hull.p * act_->yg - m_hull.q * act_->xg;
        act_->p = m_hull.p; //+ w_appn_frme*act_->yg - v_appn_frme*act_->zg;
        act_->q = m_hull.q; //+ w_appn_frme*act_->xg + u_appn_frme*act_->zg;
        act_->r = m_hull.r; //+ u_appn_frme*act_->yg + v_appn_frme*act_->xg;

        act_->u_eff = act_->u;
        act_->v_eff = act_->v;
        act_->w_eff = act_->w + act_->actuated_w;
        act_->p_eff = act_->p + act_->actuated_p;
        act_->q_eff = act_->q + act_->actuated_q;
        act_->r_eff = act_->r;

        m_appendage[n] = *act_;
    }

    m_hull.p = 0;
    m_hull.p_eff = 0;
}

//---------------------------------------------------------
// Procedure: compute pose

void SimUnderseaVehicle::computePose(double DT)
{
    // Converting the vehicle velocity to NED
    m_hull.ydot = m_hull.u * cos(m_hull.heading) * cos(m_hull.pitch) +
                  m_hull.v * (cos(m_hull.heading) * sin(m_hull.pitch) * sin(m_hull.roll) -
                              sin(m_hull.heading) * cos(m_hull.roll)) +
                  m_hull.w * (sin(m_hull.heading) * sin(m_hull.roll) +
                              cos(m_hull.heading) * cos(m_hull.roll) * sin(m_hull.pitch));

    m_hull.xdot = m_hull.u * sin(m_hull.heading) * cos(m_hull.pitch) +
                  m_hull.v * (cos(m_hull.heading) * cos(m_hull.roll) +
                              sin(m_hull.roll) * sin(m_hull.pitch) * sin(m_hull.heading)) +
                  m_hull.w * (sin(m_hull.pitch) * sin(m_hull.heading) * cos(m_hull.roll) -
                              cos(m_hull.heading) * sin(m_hull.roll));

    m_hull.ddot = -m_hull.u * sin(m_hull.pitch) + m_hull.v * cos(m_hull.pitch) * sin(m_hull.roll) +
                  m_hull.w * cos(m_hull.pitch) * cos(m_hull.roll);

    // Converting p q r to rollrate pitchrate and headingrate
    m_hull.rollrate = m_hull.p + m_hull.q * sin(m_hull.roll) * tan(m_hull.pitch) +
                      m_hull.r * cos(m_hull.roll) * tan(m_hull.pitch);

    m_hull.pitchrate = m_hull.q * cos(m_hull.roll) - m_hull.r * sin(m_hull.roll);

    m_hull.headingrate = m_hull.q * sin(m_hull.roll) / cos(m_hull.pitch) +
                         m_hull.r * cos(m_hull.roll) / cos(m_hull.pitch);

    // m_hull.rollrate = m_hull.p;
    // m_hull.pitchrate = m_hull.q;
    // m_hull.headingrate = m_hull.r;

    // Integrating to compute the pose
    m_hull.x += m_hull.xdot * DT;
    m_hull.y += m_hull.ydot * DT;
    m_hull.depth += m_hull.ddot * DT;

    if (m_hull.roll < -M_PI)
        m_hull.roll = M_PI;
    if (m_hull.roll > M_PI)
        m_hull.roll = -M_PI;

    if (m_hull.pitch < -M_PI)
        m_hull.pitch = M_PI;
    if (m_hull.pitch > M_PI)
        m_hull.pitch = -M_PI;

    if (m_hull.heading < 0)
        m_hull.heading = 2 * M_PI;
    if (m_hull.heading > 2 * M_PI)
        m_hull.heading = 0.0;

    // m_hull.roll     += m_hull.rollrate * DT;
    m_hull.pitch += m_hull.pitchrate * DT;
    m_hull.heading += m_hull.headingrate * DT;

    // We hold the pose to zero during the first few seconds until the forces come to
    // an equilibrium state
    if (m_bind_pose)
    {
        m_hull.roll = 0;
        m_hull.pitch = 0;
        m_hull.heading = 0;
        m_hull.x = 0;
        m_hull.y = 0;
        m_hull.depth = 0;
    }

    // m_hull.roll     = 0;
    // m_hull.pitch    = 0;

    // Propagating main hull pose to actuators
    for (int n = 0; n < static_cast<int>(m_appendage.size()); n++)
    {
        HULL_DYN* act_vector = &m_appendage[n];
        act_vector->roll = m_hull.roll;
        act_vector->pitch = m_hull.pitch;
        act_vector->heading = m_hull.heading;

        m_appendage[n] = *act_vector;
    }

    // TO DO - change the buoyancy at the surface instead of this

    //   // When the vehicle is on the surface
    // if (vehicle_pose.depth.value() < 0.0){
    //   vehicle_pose.roll = 0.0 * boost::units::si::radians;
    //   vehicle_pose.pitch = 0.0 * boost::units::si::radians;
    //   vehicle_velocity.p = 0;
    //   vehicle_velocity.q = 0;
    // }
}

//---------------------------------------------------------
// Handle ACTUATOR_DATA data
void SimUnderseaVehicle::handle_actuator_data(
    double, int, const lamss::autonomy::hybrid_uuv::ACTUATOR_DATA& act_)
{
    // std::cout<<"ACTUATOR_DATA received -------------"<<std::endl;

    // As a response, we publish a ACTUATOR_STATUS message that contains current actuator positions
    //    mostly for debugging purposes
    lamss::autonomy::hybrid_uuv::Sim act_status_msg_;
    act_status_msg_.set_time(MOOSTime());
    act_status_msg_.set_platform_id(1);
    lamss::autonomy::hybrid_uuv::ACTUATOR2* act_status_;

    // Iterating through the actuators in the message
    for (int j = 0; j < act_.actuator2_size(); j++)
    {
        // Iterating through the configured actuators
        for (int n = 0; n < static_cast<int>(m_appendage.size()); n++)
        {
            HULL_DYN* act_vector = &m_appendage[n];
            if (act_vector->index == act_.actuator2(j).actuator_id())
            {
                // std::cout<<"Actuator name (app):   "<< act_vector->hull_name << std::endl;
                // std::cout<<"Actuator name (msg): "<< act_.actuator2(j).actuator_name() << std::endl;
                // std::cout<<"Actuator ID:     "<< act_.actuator2(j).actuator_id() << std::endl;

                // Filling in actuator info for the actuator status message
                act_status_ = act_status_msg_.mutable_act_data()->add_actuator2();
                act_status_->set_actuator_name(act_.actuator2(j).actuator_name());
                act_status_->set_actuator_id(act_.actuator2(j).actuator_id());

                if (act_.actuator2(j).has_rpm())
                {
                    act_vector->RPM_cmd = act_.actuator2(j).rpm();
                    // std::cout<<"      RPM cmd:       "<< act_.actuator2(j).rpm() << std::endl;

                    act_status_->set_rpm(act_vector->RPM); // Actuator status msg
                }
                if (act_.actuator2(j).has_rel_roll())
                {
                    act_vector->rel_roll_cmd = act_.actuator2(j).rel_roll() * M_PI / 180;
                    if (act_.actuator2(j).has_rel_roll_rate())
                    {
                        act_vector->rel_roll_maxrate = act_.actuator2(j).rel_roll_rate();
                    }
                    // std::cout<<"      Rel roll cmd:  "<< act_.actuator2(j).rel_roll() << std::endl;

                    act_status_->set_rel_roll(act_vector->rel_roll); // Actuator status msg
                }
                if (act_.actuator2(j).has_rel_pitch())
                {
                    act_vector->rel_pitch_cmd = act_.actuator2(j).rel_pitch() * M_PI / 180;
                    if (act_.actuator2(j).has_rel_pitch_rate())
                    {
                        act_vector->rel_pitch_maxrate = act_.actuator2(j).rel_pitch_rate();
                    }
                    // std::cout<<"      Rel pitch cmd: "<< act_.actuator2(j).rel_pitch() << std::endl;

                    act_status_->set_rel_pitch(act_vector->rel_pitch); // Actuator status msg
                }
                if (act_.actuator2(j).has_rel_heading())
                {
                    act_vector->rel_heading = act_.actuator2(j).rel_heading() * M_PI / 180;
                    // std::cout<<"      Rel hdg cmd:   "<< act_.actuator2(j).rel_heading() << std::endl;

                    act_status_->set_rel_heading(act_vector->rel_heading); // Actuator status msg
                }
                if (act_.actuator2(j).has_xg())
                {
                    act_vector->xg = act_.actuator2(j).xg();
                    if (act_.actuator2(j).has_xg_rate())
                    {
                        act_vector->xg_maxrate = act_.actuator2(j).xg_rate();
                    }
                    // std::cout<<"      Xg cmd:        "<< act_.actuator2(j).xg() << std::endl;

                    act_status_->set_xg(act_vector->xg); // Actuator status msg
                }
                if (act_.actuator2(j).has_yg())
                {
                    act_vector->yg = act_.actuator2(j).yg();
                    if (act_.actuator2(j).has_yg_rate())
                    {
                        act_vector->yg_maxrate = act_.actuator2(j).yg_rate();
                    }
                    // std::cout<<"      Yg cmd:        "<< act_.actuator2(j).yg() << std::endl;

                    act_status_->set_yg(act_vector->yg); // Actuator status msg
                }
                if (act_.actuator2(j).has_zg())
                {
                    act_vector->zg_cmd = act_.actuator2(j).zg();
                    if (act_.actuator2(j).has_zg_rate())
                    {
                        act_vector->zg_maxrate = act_.actuator2(j).zg_rate();
                    }
                    // std::cout<<"      Zg cmd:        "<< act_.actuator2(j).zg() << std::endl;

                    act_status_->set_zg(act_vector->zg); // Actuator status msg
                }
                if (act_.actuator2(j).has_mass())
                {
                    act_vector->mass_cmd = act_.actuator2(j).mass();
                    if (act_.actuator2(j).has_mass_rate())
                    {
                        act_vector->mass_maxrate = act_.actuator2(j).mass_rate();
                    }
                    // std::cout<<"      Angle cmd:     "<< act_.actuator2(j).angle() << std::endl;

                    act_status_->set_mass(act_vector->mass); // Actuator status msg
                }
                if (act_.actuator2(j).has_buoyancy())
                {
                    act_vector->byncy_kg_cmd = act_.actuator2(j).buoyancy();
                    if (act_.actuator2(j).has_buoyancy_rate())
                    {
                        act_vector->byncy_kg_maxrate = act_.actuator2(j).buoyancy_rate();
                    }
                    // std::cout<<"      Buoyancy cmd:     "<< act_.actuator2(j).buoyancy() << std::endl;

                    act_status_->set_buoyancy(act_vector->buoyancy_kg); // Actuator status msg
                }
                if (act_.actuator2(j).has_angle())
                {
                    act_vector->angle_cmd = act_.actuator2(j).angle() * M_PI / 180;
                    // std::cout<<"      Angle cmd:     "<< act_.actuator2(j).angle() << std::endl;

                    act_status_->set_angle(act_vector->angle); // Actuator status msg
                }
                if (act_.actuator2(j).has_is_deployed())
                {
                    act_vector->is_deployed = act_.actuator2(j).is_deployed();
                    // std::cout<<"      Deployed? cmd: "<< act_.actuator2(j).is_deployed() << std::endl;
                    // std::cout<<"------------------------------------"   <<std::endl;
                    if (act_vector->is_deployed != act_vector->is_deployed_prev)
                    {
                        // State has changed. Re-calculate hydro-coefficients
                        computeHydroCoefficients();
                        act_vector->is_deployed_prev = act_vector->is_deployed;
                    }
                }
            }
            m_appendage[n] = *act_vector;
        }
    }

    // Publishing the actuator status message
    std::string serialized2;
    serialize_for_moos(&serialized2, act_status_msg_);
    Notify("ACTUATOR_STATUS", serialized2);
}

//---------------------------------------------------------
// Handle VECTORS_CURRENT_RESPONSE data
void SimUnderseaVehicle::handle_current_response(
    double, int, const lamss::autonomy::hybrid_uuv::CurrentResponse& current_)
{
    if (current_.has_ref_current_xdot() && !std::isnan(current_.ref_current_xdot()))
        m_current_xdot = current_.ref_current_xdot();
    if (current_.has_ref_current_ydot() && !std::isnan(current_.ref_current_ydot()))
        m_current_ydot = current_.ref_current_ydot();

    // Converting current to body fixed
    lamss::core::NED2Body(m_current_u, m_current_v, m_current_w, m_current_xdot, m_current_ydot, 0,
                          m_hull.roll * 180 / M_PI, m_hull.pitch * 180 / M_PI,
                          m_hull.heading * 180 / M_PI);
}

//---------------------------------------------------------
// Publish simulated ground truth info
void SimUnderseaVehicle::publishGroundTruth()
{
    // Publish the ground truth pose and position
    std::stringstream node_report;
    node_report << "NAME=" << "platform " << m_platform_id << ",TYPE=" << "uuv"
                << ",TIME=" << std::setprecision(12) << MOOSTime() << ",X=" << std::fixed
                << m_hull.x << ",Y=" << std::fixed << m_hull.y << ",SPD=" << std::fixed << m_hull.u
                << ",DEP=" << std::fixed << m_hull.depth << ",HDG=" << std::fixed
                << m_hull.heading * 180 / M_PI << ",LENGTH=" << std::fixed << m_hull.length;
    // std::cout << "Publishing node report: " << node_report.str() << '\n';
    Notify("NODE_REPORT", node_report.str());

    // // Publish RAW_IMU_DATA
    // lamss::autonomy::hybrid_uuv::Sim imu_data;
    // imu_data.set_time(MOOSTime());
    // imu_data.set_platform_id(m_platform_id);
    // imu_data.mutable_imu_data()->set_roll(m_hull.roll*180/M_PI);
    // imu_data.mutable_imu_data()->set_pitch(m_hull.pitch*180/M_PI);   // Nose down is IMU positive pitch
    // imu_data.mutable_imu_data()->set_heading(m_hull.heading*180/M_PI);
    // std::string serialized;
    // serialize_for_moos(&serialized,imu_data);
    // Notify("VECTORS_IMU_DATA", serialized);
    lamss::autonomy::hybrid_uuv::Frontseat imu_data;
    imu_data.set_time(MOOSTime());
    imu_data.mutable_euler_angles()->set_roll(m_hull.roll * 180 / M_PI);
    imu_data.mutable_euler_angles()->set_pitch(m_hull.pitch * 180 / M_PI);
    imu_data.mutable_euler_angles()->set_heading(m_hull.heading * 180 / M_PI);
    std::string serialized1;
    serialize_for_moos(&serialized1, imu_data);
    Notify("RAW_IMU_DATA", serialized1);

    // Publish RAW_DEPTH_DATA
    lamss::autonomy::hybrid_uuv::Sim depth_data;
    depth_data.set_time(MOOSTime());
    depth_data.set_platform_id(m_platform_id);
    depth_data.mutable_depth_data()->set_depth(m_hull.depth);
    std::string serialized;
    serialize_for_moos(&serialized, depth_data);
    Notify("VECTORS_DEPTH_DATA", serialized);

    // Publish navigation solution
    double lat = 0;
    double lon = 0;
    if (!std::isnan(m_hull.x) && !std::isnan(m_hull.y))
    {
        if (!m_geodesy.UTM2LatLong(m_hull.x, m_hull.y, lat, lon))
        {
            std::cout << "Error in converting local coordinates to global" << std::endl;
        }
        else
        {
            // Publishing VECTORS ground truth
            // TO DO - maybe extend to a full report with all velocity & acceleration info
            lamss::autonomy::hybrid_uuv::Sim node_gt;
            node_gt.set_time(MOOSTime());
            node_gt.set_platform_id(m_platform_id);
            node_gt.mutable_node_report()->set_lat(lat);
            node_gt.mutable_node_report()->set_lon(lon);
            node_gt.mutable_node_report()->set_speed(m_hull.u);
            node_gt.mutable_node_report()->set_depth(m_hull.depth);
            node_gt.mutable_node_report()->set_heading(m_hull.heading * 180 / M_PI);
            node_gt.mutable_node_report()->set_pitch(m_hull.pitch * 180 / M_PI);
            node_gt.mutable_node_report()->set_roll(m_hull.roll * 180 / M_PI);
            node_gt.mutable_node_report()->set_x(m_hull.x);
            node_gt.mutable_node_report()->set_y(m_hull.y);
            // GT velocities and accelerations
            node_gt.mutable_node_report()->set_u(m_hull.u);
            node_gt.mutable_node_report()->set_v(m_hull.v);
            node_gt.mutable_node_report()->set_w(m_hull.w);
            node_gt.mutable_node_report()->set_p(m_hull.p);
            node_gt.mutable_node_report()->set_q(m_hull.q);
            node_gt.mutable_node_report()->set_r(m_hull.r);
            node_gt.mutable_node_report()->set_udot(m_hull.udot);
            node_gt.mutable_node_report()->set_vdot(m_hull.vdot);
            node_gt.mutable_node_report()->set_wdot(m_hull.wdot);
            node_gt.mutable_node_report()->set_pdot(m_hull.pdot);
            node_gt.mutable_node_report()->set_qdot(m_hull.qdot);
            node_gt.mutable_node_report()->set_rdot(m_hull.rdot);
            serialize_for_moos(&serialized, node_gt);
            Notify("VECTORS_GROUNDTRUTH", serialized);

            // Notify("NAV_X", m_hull.x);
            // Notify("NAV_Y", m_hull.y);
            // Notify("NAV_Z", -1*m_hull.depth); // MOOS convention z = -depth
            // Notify("NAV_LAT", lat);
            // Notify("NAV_LONG", lon);
            // Notify("NAV_DEPTH", m_hull.depth);
            // Notify("NAV_SPEED", m_hull.u);
            // Notify("NAV_ROLL", m_hull.roll*180/M_PI);
            // Notify("NAV_PITCH", m_hull.pitch*180/M_PI);
            // Notify("NAV_HEADING", m_hull.heading*180/M_PI);

            // LAMSS uMVS_Bluefin legacy outputs. Publishing in MOOS legacy convension
            Notify(m_legacy_prefix + "X", m_hull.x);
            Notify(m_legacy_prefix + "Y", m_hull.y);
            Notify(m_legacy_prefix + "LATITUDE", lat);
            Notify(m_legacy_prefix + "LONGITUDE", lon);
            Notify(m_legacy_prefix + "Z", -1 * m_hull.depth); // Positive up
            Notify(m_legacy_prefix + "TOW_POS_X", m_hull.x);
            Notify(m_legacy_prefix + "TOW_POS_Y", m_hull.y);
            Notify(m_legacy_prefix + "TOW_POS_Z", -1 * m_hull.depth); // Positive up

            // Converting heading to yaw.
            double yaw_rad =
                m_hull.heading > M_PI ? -1 * (m_hull.heading - 2 * M_PI) : -m_hull.heading;
            Notify(m_legacy_prefix + "YAW", yaw_rad);
            Notify(m_legacy_prefix + "YAW_RATE", -1 * m_hull.rdot);
            Notify(m_legacy_prefix + "DEPTH", m_hull.depth);
            Notify(m_legacy_prefix + "SPEED", m_hull.u);
            Notify(m_legacy_prefix + "HEADING", m_hull.heading * 180 / M_PI); // in degrees
            Notify(m_legacy_prefix + "BODY_VEL_Y", m_hull.u);                 // Y is surge
            Notify(m_legacy_prefix + "BODY_VEL_X", -m_hull.v); // X is sway. But positive port
            Notify(m_legacy_prefix + "BODY_VEL_Z", -m_hull.w); // Z is heave, positive up
            Notify(m_legacy_prefix + "PITCH", m_hull.pitch);   // in radians
            Notify(m_legacy_prefix + "PITCH_RATE", m_hull.q);  // in radians
            Notify(m_legacy_prefix + "ROLL", m_hull.roll);     // in radians
            // Notify(m_log_time_sufix+"RUDDER",dfRudder);
            // Notify(m_log_time_sufix+"ELEVATOR",dfElevator);
            // Notify(m_log_time_sufix+"RPM",dfRPM);
            Notify(m_legacy_prefix + "TOW_VEL_X", -m_hull.v); // X is sway. But positive port
            Notify(m_legacy_prefix + "TOW_VEL_Y", m_hull.u);  // Y is surge
            Notify(m_legacy_prefix + "TOW_VEL_Z", -m_hull.w); // Z is heave, positive up
        }
    }
    else
    {
        std::cout << "ERROR: invalid x and y positions. Not publishing NAV_*" << std::endl;
    }

    std::cout << " Pose-------------------------------" << std::endl;
    // std::cout<<"x:     "<< m_hull.x << std::endl;
    // std::cout<<"y:     "<< m_hull.y << std::endl;
    // std::cout<<"depth: "<< m_hull.depth << std::endl;
    // std::cout<<"xdot:  "<< m_hull.xdot << std::endl;
    // std::cout<<"vdot:  "<< m_hull.ydot << std::endl;
    // std::cout<<"ddot:  "<< m_hull.ddot << std::endl;
    std::cout << "u:   " << m_hull.u << std::endl;
    std::cout << "v:   " << m_hull.v << std::endl;
    std::cout << "w:   " << m_hull.w << std::endl;
    std::cout << "p:   " << m_hull.p << std::endl;
    std::cout << "q:   " << m_hull.q << std::endl;
    std::cout << "r:   " << m_hull.r << std::endl;
    std::cout << "roll deg:     " << m_hull.roll * 180 / M_PI << std::endl;
    std::cout << "pitch deg:    " << m_hull.pitch * 180 / M_PI << std::endl;
    std::cout << "heading deg:  " << m_hull.heading * 180 / M_PI << std::endl;
    std::cout << "Eff buoyancy: " << m_hull.buoyancy_N_eff << std::endl;
    std::cout << "Boyancy (kg): " << m_hull.buoyancy_kg << std::endl;
    std::cout << "Xg:     " << m_hull.xg << std::endl;
    std::cout << "Yg:     " << m_hull.yg << std::endl;
    std::cout << "Zg:     " << m_hull.zg << std::endl;
    std::cout << "------------------------------------" << std::endl;
    // std::cout<<"Test config: " << m_test_str << std::endl;

    // std::cout<<"Forces-----------------------------"<<std::endl;
    // for (int n=0; n<m_appendage.size(); n++){
    //   HULL_DYN *act_vector = &m_appendage[n];
    //   std::cout<<"Actuator name: "<< act_vector->hull_name << std::endl;
    //   std::cout<<"ACTUATOR FORCE X:   "<< act_vector->X << std::endl;
    //   std::cout<<"ACTUATOR FORCE Y:   "<< act_vector->Y << std::endl;
    //   std::cout<<"ACTUATOR FORCE Z:   "<< act_vector->Z << std::endl;
    //   std::cout<<"ACTUATOR FORCE K:   "<< act_vector->K << std::endl;
    //   std::cout<<"ACTUATOR FORCE M:   "<< act_vector->M << std::endl;
    //   std::cout<<"ACTUATOR FORCE N:   "<< act_vector->N << std::endl;
    //   std::cout<<"u:   "<< act_vector->u << std::endl;
    //   std::cout<<"v:   "<< act_vector->v << std::endl;
    //   std::cout<<"w:   "<< act_vector->w << std::endl;
    //   std::cout<<"p:   "<< act_vector->p << std::endl;
    //   std::cout<<"q:   "<< act_vector->q << std::endl;
    //   std::cout<<"r:   "<< act_vector->r << std::endl;
    //   std::cout<<"YuuDelta:   "<< act_vector->YuuDelta << std::endl;
    //   std::cout<<"ZuuDelta:   "<< act_vector->ZuuDelta << std::endl;
    //   std::cout<<"MuuDelta:   "<< act_vector->MuuDelta << std::endl;
    //   std::cout<<"NuuDelta:   "<< act_vector->NuuDelta << std::endl;
    //   std::cout<<"Angle:   "<< act_vector->angle*180/M_PI << std::endl;
    //   std::cout<<"RPM:     "<< act_vector->RPM << std::endl;
    // }

    std::cout << "TOTAL FORCE X:   " << m_hull.X << std::endl;
    std::cout << "TOTAL FORCE Y:   " << m_hull.Y << std::endl;
    std::cout << "TOTAL FORCE Z:   " << m_hull.Z << std::endl;
    std::cout << "TOTAL FORCE K:   " << m_hull.K << std::endl;
    std::cout << "TOTAL FORCE M:   " << m_hull.M << std::endl;
    std::cout << "TOTAL FORCE N:   " << m_hull.N << std::endl;
    std::cout << "------------------------------------" << std::endl;

    // std::cout<<"Accelerations-----------------------"<<std::endl;
    // std::cout<<"TOTAL Accel udot:   "<< m_hull.udot << std::endl;
    // std::cout<<"TOTAL Accel vdot:   "<< m_hull.vdot << std::endl;
    // std::cout<<"TOTAL Accel wdot:   "<< m_hull.wdot << std::endl;
    // std::cout<<"TOTAL Accel pdot:   "<< m_hull.pdot << std::endl;
    // std::cout<<"TOTAL Accel qdot:   "<< m_hull.qdot << std::endl;
    // std::cout<<"TOTAL Accel rdot:   "<< m_hull.rdot << std::endl;
}

//---------------------------------------------------------
// Returns the altitude for the requested x/y, using the latest bathy response information
double SimUnderseaVehicle::computeAltitude(double x, double y, double veh_depth)
{
    double dist_x = x - m_latest_bathy.ref_x;
    double dist_y = y - m_latest_bathy.ref_y;

    double bathy_along_x =
        m_latest_bathy.A_xx * pow(dist_x, 2) + m_latest_bathy.B_x * dist_x + m_latest_bathy.ref_alt;
    double bathy_along_y =
        m_latest_bathy.A_yy * pow(dist_y, 2) + m_latest_bathy.B_y * dist_y + m_latest_bathy.ref_alt;

    double water_depth = (bathy_along_x + bathy_along_y) / 2;
    double altitude = water_depth - veh_depth;

    // TO DO -  we are simply using the average for now. Improvements might be required
    return altitude;
}

//---------------------------------------------------------
// Converts earth-fixed current response to body-fixed, according to the current vehicle pose
void SimUnderseaVehicle::convertCurrentRespose()
{
    // Converting current to body fixed
    lamss::core::NED2Body(m_current_u, m_current_v, m_current_w, m_current_xdot, m_current_ydot, 0,
                          m_hull.roll * 180 / M_PI, m_hull.pitch * 180 / M_PI,
                          m_hull.heading * 180 / M_PI);
}

//------------------------------------------------------------
// Procedure: Log hydro calculation summary()

void SimUnderseaVehicle::logHydroSummary()
{
    std::string suffix = "";
    if (m_log_time_sufix)
        suffix = MOOSGetTimeStampString();
    std::ofstream logFile;
    std::string filename = m_log_path;
    filename.append("/");
    filename.append(m_log_name);
    filename.append(suffix);
    filename.append(".txt");
    std::remove(filename.c_str());
    logFile.open(filename, std::ios::app);
    logFile << "==========================================================================="
            << " \n";
    logFile << "Hydrodynamic calculations by uVECTORSUnderseaVehicle for the platform "
            << m_veh_name << ". \n";
    logFile << "Timestamp: " << MOOSGetTimeStampString() << " \n";
    logFile << "==========================================================================="
            << " \n";
    logFile << "                                                                           "
            << " \n";
    logFile << "                                                                           "
            << " \n";
    logFile << "Length      = " << m_hull.length << " \n";
    logFile << "Diameter    = " << m_hull.diam << " \n";
    logFile << "Mass        = " << m_hull.mass << " \n";
    logFile << "Buoyancy(kg)= " << m_hull.buoyancy_kg << " \n";
    logFile << "                                                                           "
            << " \n";
    logFile << "Xg   = " << m_hull.xg << "  |  Xb   = " << m_hull.xb << " \n";
    logFile << "Yg   = " << m_hull.yg << "  |  Yb   = " << m_hull.yb << " \n";
    logFile << "Zg   = " << m_hull.zg << "  |  Zb   = " << m_hull.zb << " \n";
    logFile << "Ixx  = " << m_hull.Ixx << " \n";
    logFile << "Iyy  = " << m_hull.Iyy << " \n";
    logFile << "Izz  = " << m_hull.Izz << " \n";
    logFile << "                                                                           "
            << " \n";
    logFile << "---------------------------------------------------------------------------"
            << " \n";
    logFile << " Main hull hydrodynamic coefficients " << " \n";
    logFile << "---------------------------------------------------------------------------"
            << " \n";
    logFile << "Xudot = " << m_hull.Xudot << " \n";
    logFile << "Xvr   = " << m_hull.Xvr << " \n";
    logFile << "Xrr   = " << m_hull.Xrr << " \n";
    logFile << "Xwq   = " << m_hull.Xwq << " \n";
    logFile << "Xqq   = " << m_hull.Xqq << " \n";
    logFile << "Xuu   = " << m_hull.Xuu << " \n";
    logFile << "                                                                           "
            << " \n";
    logFile << "Yvdot = " << m_hull.Yvdot << " \n";
    logFile << "Yrdot = " << m_hull.Yrdot << " \n";
    logFile << "Yv    = " << m_hull.Yv << " \n";
    logFile << "Yr    = " << m_hull.Yr << " \n";
    logFile << "Yuv   = " << m_hull.Yuv << " \n";
    logFile << "Yur   = " << m_hull.Yur << " \n";
    logFile << "Yvv   = " << m_hull.Yvv << " \n";
    logFile << "Yrr   = " << m_hull.Yrr << " \n";
    logFile << "Ywp   = " << m_hull.Ywp << " \n";
    logFile << "Ypq   = " << m_hull.Ypq << " \n";
    logFile << "                                                                           "
            << " \n";
    logFile << "Zwdot = " << m_hull.Zwdot << " \n";
    logFile << "Zqdot = " << m_hull.Zqdot << " \n";
    logFile << "Zw    = " << m_hull.Zw << " \n";
    logFile << "Zq    = " << m_hull.Zq << " \n";
    logFile << "Zuw   = " << m_hull.Zuw << " \n";
    logFile << "Zuq   = " << m_hull.Zuq << " \n";
    logFile << "Zww   = " << m_hull.Zww << " \n";
    logFile << "Zqq   = " << m_hull.Zqq << " \n";
    logFile << "Zvp   = " << m_hull.Zvp << " \n";
    logFile << "Zrp   = " << m_hull.Zrp << " \n";
    logFile << "                                                                           "
            << " \n";
    logFile << "Kpdot = " << m_hull.Kpdot << " \n";
    logFile << "Kpp   = " << m_hull.Kpp << " \n";
    logFile << "                                                                           "
            << " \n";
    logFile << "Mwdot = " << m_hull.Mwdot << " \n";
    logFile << "Mqdot = " << m_hull.Mqdot << " \n";
    logFile << "Mw    = " << m_hull.Mw << " \n";
    logFile << "Mq    = " << m_hull.Mq << " \n";
    logFile << "Muw   = " << m_hull.Muw << " \n";
    logFile << "Muq   = " << m_hull.Muq << " \n";
    logFile << "Mww   = " << m_hull.Mww << " \n";
    logFile << "Mqq   = " << m_hull.Mqq << " \n";
    logFile << "Mvp   = " << m_hull.Mvp << " \n";
    logFile << "Mrp   = " << m_hull.Mrp << " \n";
    logFile << "                                                                           "
            << " \n";
    logFile << "Nvdot = " << m_hull.Nvdot << " \n";
    logFile << "Nrdot = " << m_hull.Nrdot << " \n";
    logFile << "Nv    = " << m_hull.Nv << " \n";
    logFile << "Nr    = " << m_hull.Nr << " \n";
    logFile << "Nuv   = " << m_hull.Nuv << " \n";
    logFile << "Nur   = " << m_hull.Nur << " \n";
    logFile << "Nvv   = " << m_hull.Nvv << " \n";
    logFile << "Nrr   = " << m_hull.Nrr << " \n";
    logFile << "Nwp   = " << m_hull.Nwp << " \n";
    logFile << "Npq   = " << m_hull.Npq << " \n";
    logFile << "                                                                           "
            << " \n";
    logFile << "---------------------------------------------------------------------------"
            << " \n";
    logFile << " Appendage hydrodynamic coefficients " << " \n";
    logFile << "---------------------------------------------------------------------------"
            << " \n";
    for (int n = 0; n < static_cast<int>(m_appendage.size()); n++)
    {
        HULL_DYN* act_ = &m_appendage[n];

        logFile << "Actuator ID   = " << act_->index << " \n";
        logFile << "Actuator Name = " << act_->hull_name << " \n";
        logFile << "Orientation   = " << act_->orint_deg << " \n";
        logFile << "Xg   = " << act_->xg << "  |  Xb   = " << act_->xb << " \n";
        logFile << "Yg   = " << act_->yg << "  |  Yb   = " << act_->yb << " \n";
        logFile << "Zg   = " << act_->zg << "  |  Zb   = " << act_->zb << " \n";
        logFile << "                                                                         "
                << " \n";
        logFile << "XuuDelta   = " << act_->XuuDelta << " \n";
        logFile << "YuuDelta   = " << act_->YuuDelta << " \n";
        logFile << "ZuuDelta   = " << act_->ZuuDelta << " \n";
        logFile << "KuuDelta   = " << act_->KuuDelta << " \n";
        logFile << "MuuDelta   = " << act_->MuuDelta << " \n";
        logFile << "NuuDelta   = " << act_->NuuDelta << " \n";
        logFile << "                                                                         "
                << " \n";
        logFile << "Xprop     = " << act_->Xprop << " \n";
        logFile << "XpropSq   = " << act_->XpropSq << " \n";
        logFile << "Yprop     = " << act_->Yprop << " \n";
        logFile << "YpropSq   = " << act_->YpropSq << " \n";
        logFile << "Zprop     = " << act_->YpropSq << " \n";
        logFile << "ZpropSq   = " << act_->ZpropSq << " \n";
        logFile << "Kprop     = " << act_->Kprop << " \n";
        logFile << "KpropSq   = " << act_->KpropSq << " \n";
        logFile << "Mprop     = " << act_->Mprop << " \n";
        logFile << "MpropSq   = " << act_->MpropSq << " \n";
        logFile << "Nprop     = " << act_->Nprop << " \n";
        logFile << "NpropSq   = " << act_->NpropSq << " \n";
        logFile << "                                                                         "
                << " \n";
        logFile << "srf_taperR    = " << act_->srf_taperR << " \n";
        logFile << "srf_cord      = " << act_->srf_cord << " \n";
        logFile << "srf_cl        = " << act_->srf_cl << " \n";
        logFile << "                                                                         "
                << " \n";
        logFile << "Actuator State (is deployed?) = " << act_->is_deployed << " \n";
        logFile << "---------------------------------------------------------------------------"
                << " \n";
    }
    logFile.close();

    // std::cout<<"====================================" << std::endl;
    // std::cout<<"CALCULATED HYDRODYNAMIC COEFFICIENTS" << std::endl;
    // std::cout<<"====================================" << std::endl;
    // std::cout<< std::endl;
    // std::cout<<"Xudot:   " << m_hull.Xudot << std::endl;
    // std::cout<<"Xvr:     " << m_hull.Xvr << std::endl;
    // std::cout<<"Xrr:     " << m_hull.Xrr << std::endl;
    // std::cout<<"Xwq:     " << m_hull.Xwq << std::endl;
    // std::cout<<"Xqq:     " << m_hull.Xqq << std::endl;
    // std::cout<<"Xuu:     " << m_hull.Xuu << std::endl;
    // std::cout<< std::endl;
    // std::cout<<"Yvdot:   " << m_hull.Yvdot << std::endl;
    // std::cout<<"Yrdot:   " << m_hull.Yrdot << std::endl;
    // std::cout<<"Yv:      " << m_hull.Yv << std::endl;
    // std::cout<<"Yr:      " << m_hull.Yr << std::endl;
    // std::cout<<"Yuv:     " << m_hull.Yuv << std::endl;
    // std::cout<<"Yur:     " << m_hull.Yur << std::endl;
    // std::cout<<"Yvv:     " << m_hull.Yvv << std::endl;
    // std::cout<< std::endl;
    // std::cout<<"Zwdot:   " << m_hull.Zwdot << std::endl;
    // std::cout<<"Zqdot:   " << m_hull.Zqdot << std::endl;
    // std::cout<<"Zw:      " << m_hull.Zw << std::endl;
    // std::cout<<"Zq:      " << m_hull.Zq << std::endl;
    // std::cout<<"Zuw:     " << m_hull.Zuw << std::endl;
    // std::cout<<"Zuq:     " << m_hull.Zuq << std::endl;
    // std::cout<<"Zww:     " << m_hull.Zww << std::endl;
    // std::cout<< std::endl;
    // std::cout<<"Mwdot:   " << m_hull.Mwdot << std::endl;
    // std::cout<<"Mw:      " << m_hull.Mw << std::endl;
    // std::cout<<"Mq:      " << m_hull.Mq << std::endl;
    // std::cout<<"Muw:     " << m_hull.Muw << std::endl;
    // std::cout<<"Muq:     " << m_hull.Muq << std::endl;
    // std::cout<< std::endl;
    // std::cout<<"Nvdot:   " << m_hull.Nvdot << std::endl;
    // std::cout<<"Nv:      " << m_hull.Nv << std::endl;
    // std::cout<<"Nr:      " << m_hull.Nr << std::endl;
    // std::cout<<"Nuv:     " << m_hull.Nuv << std::endl;
    // std::cout<<"Nur:     " << m_hull.Nur << std::endl;
    // std::cout<< std::endl;
    // for (int n=0; n<m_actuator_dyn.size(); n++){
    // ACTUATOR_DYN *act_vector = &m_actuator_dyn[n];
    //   std::cout<<"Actuator name: "<< act_vector->actuator_name << std::endl;
    //   std::cout<<"YuuDelta:      "<< act_vector->YuuDelta << std::endl;
    //   std::cout<<"ZuuDelta:      "<< act_vector->ZuuDelta << std::endl;
    //   std::cout<<"MuuDelta:      "<< act_vector->MuuDelta << std::endl;
    //   std::cout<<"NuuDelta:      "<< act_vector->NuuDelta << std::endl;
    //   std::cout<<"Xprop:         "<< act_vector->Xprop << std::endl;
    // }
}

//------------------------------------------------------------
// Procedure: Plot vehicle config sketch

void SimUnderseaVehicle::plotVehicleConfigSketch()
{
    // std::string suffix = "";
    // if (m_log_time_sufix)
    //   suffix = MOOSGetTimeStampString();
    // std::string filename = m_log_path; filename.append("/"); filename.append(m_plot_name);
    //                         filename.append(suffix); filename.append(".jpg");
    // // std::remove(filename.c_str());
    //
    // cv::Mat image = cv::Mat::zeros( 800, 1200, CV_64F );
    // image.setTo(cv::Scalar(255,255,255));
    //
    //
    //
    // int lineType = cv::LINE_8;
    // cv::Point hull_profile_pnts[1][m_hull.hullform_profile.size()*2];
    // for(int n=0; n<(m_hull.hullform_profile.size()); n++){
    //   PROFILE *profile = &m_hull.hullform_profile[n];
    //
    //     hull_profile_pnts[0][n] = cv::Point(profile->x*400+600, profile->Rx*400+400);
    //     hull_profile_pnts[0][m_hull.hullform_profile.size()*2-n-1] = cv::Point(profile->x*400+600, -1*profile->Rx*400+400);
    // }
    //
    // const cv::Point* ppt[1] = { hull_profile_pnts[0] };
    // int npt[] = { m_hull.hullform_profile.size()*2};
    // cv::fillPoly( image,
    //       ppt,
    //       npt,
    //       1,
    //       cv::Scalar( 0, 0, 0 ),
    //       lineType );
    //
    // cv::imwrite(filename, image);
}

//---------------------------------------------------------
// Handle UTM update
void SimUnderseaVehicle::handle_utm_update()
{
    double new_x;
    double new_y;
    lamss::core::UpdateUTMDatum(new_x, new_y, m_hull.x, m_hull.y, m_lat_origin, m_lon_origin,
                                m_lat_origin_new, m_lon_origin_new);
    m_hull.x = new_x;
    m_hull.y = new_y;

    // Now let's change the current utm origin too
    m_lat_origin = m_lat_origin_new;
    m_lon_origin = m_lon_origin_new;
    if (!m_geodesy.Initialise(m_lat_origin, m_lon_origin))
    {
        std::cout << "ERROR Geodesy re-initialization failed - FAIL" << "\n";
    }
}

//------------------------------------------------------------
// Procedure: buildReport()

bool SimUnderseaVehicle::buildReport()
{
    // m_msgs << "============================================" << endl;
    // m_msgs << "File:                                       " << endl;
    // m_msgs << "============================================" << endl;

    // ACTable actab(4);
    // actab << "Alpha | Bravo | Charlie | Delta";
    // actab.addHeaderLines();
    // actab << "one" << "two" << "three" << "four";
    // m_msgs << actab.getFormattedString();

    return (true);
}

// TO DO
// 1. Check the relative pose propagation for sub hulls
// 2. Check the relative velocity propagation for sub hulls
// 3.
