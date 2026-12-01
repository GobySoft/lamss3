/*****************************************************************/
/*    NAME: Supun Randeni                                        */
/*    ORGN: Dept of Mechanical Engineering, MIT, Cambridge MA    */
/*    FILE: ControlEngine.h                                      */
/*    DATE: 2022-01-18                                           */
/*                                                               */
/*****************************************************************/

#ifndef ControlEngine_HEADER_Vlamss
#define ControlEngine_HEADER_Vlamss

#include "MOOS/libMOOS/Thirdparty/AppCasting/AppCastingMOOSApp.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "lamss/lib_lamss_protobuf/hybrid_uuv_frontseat.pb.h"

class ControlEngine : public AppCastingMOOSApp
{
  public:
    ControlEngine();
    ~ControlEngine();

  protected: // Standard MOOSApp functions to overload
    bool OnNewMail(MOOSMSG_LIST& NewMail);
    bool Iterate();
    bool OnConnectToServer();
    bool OnStartUp();

  protected: // Standard AppCastingMOOSApp function to overload
    bool buildReport();

  protected:
    void registerVariables();

    bool setConfig_imu_config_path(std::string value);
    bool setConfig_add_mode_value_pair(std::string value_csv, std::string config_var);
    bool set_value_to_configvector(double value, int n, std::string config_var);

    void handle_raw_imu(double rcvd_time, const lamss::hybrid_uuv::protobuf::EulerAngles& raw_imu);
    void handle_raw_depth(double rcvd_time, const lamss::hybrid_uuv::protobuf::ADCData& raw_depth);
    void handle_desired_course(double rcvd_time,
                               const lamss::hybrid_uuv::protobuf::DesiredCourse& course_);
    void handle_update_pid_gains(double rcvd_time,
                                 const lamss::hybrid_uuv::protobuf::UpdatePID& upt_pid_);
    void handle_vehicle_mode(double rcvd_time,
                             const lamss::hybrid_uuv::protobuf::VehicleMode& veh_mode_);
    void write_imu_offset(double roll, double pitch, double hdg);
    void PIDControlLoop();

  private: // Configuration variables
    std::string m_imu_config_path;

    bool m_imu_postv_roll_stbd = true;
    bool m_imu_postv_pitch_up = true;
    bool m_imu_postv_hdg_clock = true;
    bool m_desired_pitch_postv_nose_up = true;
    bool m_desired_roll_postv_to_stbd = true;

    struct PID
    {
        double P = 0;
        double I = 0;
        double D = 0;
        double max_integral;
    };

    struct MODE_SPECIFIC_COFIGS
    {
        int mode_id = 1;

        PID gains_roll;
        PID gains_hdg;
        PID gains_pitch;
        PID gains_depth;
        PID gains_speed;

        double vehicle_pitch_limit = 30;
        double roll_actuator_limit = 10;
        double hdg_actuator_limit = 20;
        double pitch_actuator_limit = 20;
        double speed_actuator_min = 0.0;
        double speed_actuator_max = 100.0;
    };

    std::vector<MODE_SPECIFIC_COFIGS> m_configs;

  private: // State variables
    bool m_write_imu_config = false;

    struct POSE
    {
        double time;
        double roll;
        double pitch;
        double hdg;
        double speed;
        double depth;
    };
    POSE m_pose_offset;
    POSE m_pose_current;
    POSE m_pose_desired;
    POSE m_pose_desired_prev;

    struct ERROR
    {
        double error = 0;
        double error_integral = 0;
        double error_previous = 0;
    };
    ERROR m_error_roll;
    ERROR m_error_hdg;
    ERROR m_error_depth;
    ERROR m_error_pitch;
    ERROR m_error_speed;

    int m_vehicle_mode_id = 1;
    std::string m_vehicle_mode_name = "base";

    double m_corrective_roll = 0;
    double m_corrective_hdg = 0;
    double m_corrective_pitch = 0;
    double m_corrective_depth = 0;
    double m_corrective_speed = 0;

    bool m_kill_actuators = false;

    bool m_use_pitch_cmds = false;
    bool m_use_roll_cmds = false;
};

#endif
