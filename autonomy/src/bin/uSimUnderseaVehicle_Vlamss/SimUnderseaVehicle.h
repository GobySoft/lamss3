/*****************************************************************/
/*    NAME: Supun Randeni                                        */
/*    ORGN: Dept of Mechanical Engineering, MIT, Cambridge MA    */
/*    FILE: SimUnderseaVehicle.h                                 */
/*    DATE: 2022-03-01                                           */
/*                                                               */
/*****************************************************************/

#ifndef SimUnderseaVehicle_HEADER_Vlamss
#define SimUnderseaVehicle_HEADER_Vlamss

#include "MOOS/libMOOS/Thirdparty/AppCasting/AppCastingMOOSApp.h"
#include "goby/moos/moos_geodesy.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "lamss/lib_lamss_protobuf/hybrid_uuv_frontseat.pb.h"
#include "lamss/lib_newmat10D/newmatap.h"
#include "lamss/lib_supun_util/coordinate_transformation.h"
#include "lamss/lib_supun_util/utm_update_support.h"

// #include <opencv2/core.hpp>
// #include <opencv2/highgui/highgui.hpp>
// #include <opencv2/imgproc.hpp> // drawing shapes

class SimUnderseaVehicle : public AppCastingMOOSApp
{
  public:
    SimUnderseaVehicle();
    ~SimUnderseaVehicle();

  protected: // Standard MOOSApp functions to overload
    bool OnNewMail(MOOSMSG_LIST& NewMail);
    bool Iterate();
    bool OnConnectToServer();
    bool OnStartUp();

  protected: // Standard AppCastingMOOSApp function to overload
    bool buildReport();

  protected:
    void RegisterVariables();

    bool setHullformProfileConfig(std::string value_csv);
    bool setAddActuatorConfig(std::string value_csv);
    bool GeodesySetup();
    bool computeHydroCoefficients();
    void logHydroSummary();
    void plotVehicleConfigSketch();
    void simulationIterateThread();
    void computeDyn_nearSurfaceHydrostatics();
    void computeDyn_grounding(double DT);
    void computeDyn_hydrostatics();
    void computeDyn_appendageForces();
    void computeDyn_mainHullDynamics();
    void incrementActuatorPosition(double DT);
    void computeVelocity(double DT);
    void computePose(double DT);

    void handle_actuator_data(double rcvd_time, int platform_id,
                              const lamss::hybrid_uuv::protobuf::ACTUATOR_DATA& raw_act);
    void handle_current_response(double rcvd_time, int platform_id,
                                 const lamss::hybrid_uuv::protobuf::CurrentResponse& current_);

    void publishGroundTruth();

    double computeAltitude(double x, double y, double depth);
    void convertCurrentRespose();

    // LAMSS RELATED
    void handle_utm_update();

  private: // Configuration variables
    double m_rho = 1000;
    int m_rigid_fins = 4;
    int m_thrusters = 1;

    double m_thread_freq = 100;
    double m_startup_thread_freq = 10000;

    // Hullform profile specific
    struct PROFILE
    {
        double x = 0;
        double Rx = 0;
    };

    struct HULL_DYN
    {
        std::string hull_name = "main";
        bool is_initialized = false;

        std::vector<PROFILE> hullform_profile;
        bool is_configed_hullprofile = false;

        // for linear
        double length = 0;
        bool is_configed_length = false;
        double diam = 0;
        bool is_configed_diam = false;
        double cb = 0;
        bool is_configed_cb = false;
        double x_sep = 0; // seperation distance

        // for non-linear
        double cd = 0;
        bool is_configed_cd = false;
        double cd_res = 0;
        bool is_configed_cd_res = false;
        double cdo = 0;
        bool is_configed_cdo = false; // axis drag

        // for simulation
        double mass = 0;
        bool is_configed_mass = false;
        double buoyancy_kg = 0;
        bool is_configed_buoyancy = false;
        double buoyancy_N_eff = 0;
        double xg = 0;
        bool is_configed_xg = false;
        double yg = 0;
        bool is_configed_yg = false;
        double zg = 0;
        bool is_configed_zg = false;
        double xb = 0;
        bool is_configed_xb = false;
        double xb_eff = 0;
        double yb = 0;
        bool is_configed_yb = false;
        double zb = 0;
        bool is_configed_zb = false;
        double Ixx = 0;
        bool is_configed_Ixx = false;
        double Iyy = 0;
        bool is_configed_Iyy = false;
        double Izz = 0;
        bool is_configed_Izz = false;

        // calculated coefficients
        double Xudot = 0;
        double Xvr = 0;
        double Xrr = 0;
        double Xwq = 0;
        double Xqq = 0;
        double Xuu = 0;

        double Yvdot = 0;
        double Yrdot = 0;
        double Yv = 0;
        double Yr = 0;
        double Yuv = 0;
        double Yur = 0;
        double Yvv = 0;
        double Yrr = 0;
        double Ywp = 0;
        double Ypq = 0;

        double Zwdot = 0;
        double Zqdot = 0;
        double Zw = 0;
        double Zq = 0;
        double Zuw = 0;
        double Zuq = 0;
        double Zww = 0;
        double Zqq = 0;
        double Zvp = 0;
        double Zrp = 0;

        double Kpp = 0;
        double Kpdot = 0; // not defined

        double Mwdot = 0;
        double Mw = 0;
        double Mq = 0;
        double Muw = 0;
        double Muq = 0;
        double Mww = 0;
        double Mqq = 0;
        double Mvp = 0;
        double Mrp = 0;
        double Mqdot = 0;

        double Nvdot = 0;
        double Nv = 0;
        double Nr = 0;
        double Nuv = 0;
        double Nur = 0;
        double Nvv = 0;
        double Nrr = 0;
        double Nwp = 0;
        double Npq = 0;
        double Nrdot = 0;

        // Forces
        double X = 0;
        double Y = 0;
        double Z = 0;
        double K = 0;
        double M = 0;
        double N = 0;

        // Accelerations
        double udot = 0;
        double vdot = 0;
        double wdot = 0;
        double pdot = 0;
        double qdot = 0;
        double rdot = 0;

        // Velocities
        double u = 0;
        double v = 0;
        double w = 0;
        double p = 0;
        double q = 0;
        double r = 0;
        double u_eff = 0;
        double v_eff = 0;
        double w_eff = 0;
        double p_eff = 0;
        double q_eff = 0;
        double r_eff = 0;
        double xdot = 0;
        double ydot = 0;
        double ddot = 0;
        double rollrate = 0;
        double pitchrate = 0;
        double headingrate = 0;
        // Actuated velocities
        double actuated_u = 0;
        double actuated_v = 0;
        double actuated_w = 0;
        double actuated_p = 0;
        double actuated_q = 0;
        double actuated_r = 0;

        // Pose
        double x = 0;
        double y = 0;
        double depth = 0;
        double roll = 0;
        double pitch = 0;
        double heading = 0;

        // Actuator specific
        enum HULL_TYPE
        {
            UNKNOWN = 0,
            PRIMARY = 1,
            SECONDARY = 2,
            CONTROL_SURFACE = 3,
            FIXED_THRUSTER = 4,
            ACTUATED_THRUSTER = 5,
            ACTUATED_HULL = 6,
            BUOYANCY_ENGINE = 7,
            WEIGHT_SHIFTER = 8,
        };
        HULL_TYPE hulltype;

        int index = -1;

        // Config information for calculations
        double srf_area = 0;
        double srf_cl = M_PI;
        bool is_configured_srf_cl = false;
        double ar = 3;
        double delta_e = 0.9;
        double orint_deg = 0; // positive clockwise, 0 is aligned with topside z axis
        double srf_taperR = 0;
        bool is_configed_srf_taperR = false;
        double srf_cord = 0;
        bool is_configed_srf_cord = false;

        // calculated coefficients for control surfaces
        double XuuDelta = 0;
        bool is_configed_XuuDelta = false;
        double YuuDelta = 0;
        bool is_configed_YuuDelta = false;
        double ZuuDelta = 0;
        bool is_configed_ZuuDelta = false;
        double KuuDelta = 0;
        bool is_configed_KuuDelta = false;
        double MuuDelta = 0;
        bool is_configed_MuuDelta = false;
        double NuuDelta = 0;
        bool is_configed_NuuDelta = false;

        // calculated coefficents for propellers/thrusters
        double Xprop = 0;
        bool is_configed_Xprop = false;
        double XpropSq = 0;
        double Yprop = 0;
        bool is_configed_Yprop = false;
        double YpropSq = 0;
        double Zprop = 0;
        bool is_configed_Zprop = false;
        double ZpropSq = 0;
        double Kprop = 0;
        bool is_configed_Kprop = false;
        double KpropSq = 0;
        double Mprop = 0;
        bool is_configed_Mprop = false;
        double MpropSq = 0;
        double Nprop = 0;
        bool is_configed_Nprop = false;
        double NpropSq = 0;

        // Command
        double RPM = 0;
        double RPM_cmd = 0;
        double RPM_maxrate = 100; // Thruster's ability to change RPM in RPM/s
        double angle = 0;
        double angle_cmd = 0;
        double angle_maxrate = 10; // Ability to change the angle in deg/s
        bool is_deployed = true;
        bool is_deployed_prev = true;

        // Actuated hull specific
        double rel_roll = 0;
        double rel_roll_cmd = 0;
        double rel_roll_maxrate = 10; // in deg/s
        double rel_pitch = 0;
        double rel_pitch_cmd = 0;
        double rel_pitch_maxrate = 10; // in deg/s
        double rel_heading = 0;
        double xg_cmd = 0;
        double xg_maxrate = 10.0; // in m/s
        double yg_cmd = 0;
        double yg_maxrate = 10.0; // in m/s
        double zg_cmd = 0;
        double zg_maxrate = 10.0; // in m/s
        double mass_cmd = 0;
        double mass_maxrate = 5.0; // in kg/s
        double byncy_kg_cmd = 0;
        double byncy_kg_maxrate = 5.0; // in kg/s

        double last_incrmt_t = MOOSTime();
    };
    HULL_DYN m_hull;
    // std::vector<HULL_DYN> m_subhull;
    std::vector<HULL_DYN> m_appendage;

  private: // State variables
    // Simulation related
    double m_app_dt = 0;
    double m_sim_freq = 500;
    double m_app_time_prev = MOOSTime();
    double m_app_launch_t = MOOSTime();
    double m_startup_delay = 5;
    bool m_bind_pose = false;

    struct SIXDOF_FORCE
    {
        double X = 0;
        double Y = 0;
        double Z = 0;
        double K = 0;
        double M = 0;
        double N = 0;
    };
    SIXDOF_FORCE m_hydrostatics;
    SIXDOF_FORCE m_grounding_force;

    // struct SIXDOF_ACCEL{
    //   double udot = 0;
    //   double vdot = 0;
    //   double wdot = 0;
    //   double pdot = 0;
    //   double qdot = 0;
    //   double rdot = 0;
    // };

    // struct SIXDOF_VEL{
    //   double u = 0;
    //   double v = 0;
    //   double w = 0;
    //   double p = 0;
    //   double q = 0;
    //   double r = 0;
    // };
    // SIXDOF_VEL m_veh_vel;

    // struct SIXDOF_POSE{
    //   double x       = 0;
    //   double y       = 0;
    //   double depth   = 0;
    //   double roll    = 0;
    //   double pitch   = 0;
    //   double heading = 0;
    // };

    // Geodesy
    goby::moos::CMOOSGeodesy m_geodesy;
    double m_lat_origin;
    double m_lon_origin;

    // Bathymetric response
    struct BATHY_RESPOSE
    {
        double ref_x = 0;
        double ref_y = 0;
        double ref_alt = 10;

        // Bathy variation along x axis as a function Ax^2 + Bx + ref_alt
        double A_xx = 0;
        double B_x = 0;
        // Bathy variation along y axis as a function Ay^2 + By + ref_alt
        double A_yy = 0;
        double B_y = 0;

        // Coefficient of restitution of the ground
        double restitution_coe = 0.5;
    };
    BATHY_RESPOSE m_latest_bathy;

    // Ocean current response related
    double m_current_u = 0;
    double m_current_v = 0;
    double m_current_w = 0;
    double m_current_xdot = 0;
    double m_current_ydot = 0;

    unsigned int m_platform_id = 1;

    bool m_is_cray = true;

    // Hydro coefficient calculation related

    // Logging related
    std::string m_log_path = "";
    std::string m_log_name = "LOG_uVECTORSUnderseaVehicle_hydro_summary";
    std::string m_plot_name = "LOG_uVECTORSUnderseaVehicle_veh_config";
    std::string m_veh_name = "NONAME";
    bool m_log_time_sufix = true;

    // LAMSS related
    std::string m_legacy_prefix = "FRONTSEAT_";
    bool m_new_origin = false;
    double m_lat_origin_new;
    double m_lon_origin_new;
};

#endif
