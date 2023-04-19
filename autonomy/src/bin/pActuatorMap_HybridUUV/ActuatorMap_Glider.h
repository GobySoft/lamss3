/*****************************************************************/
/*    NAME: Supun Randeni                                        */
/*    ORGN: Dept of Mechanical Engineering, MIT, Cambridge MA    */
/*    FILE: ActuatorMap_Glider.h                                 */
/*    DATE: 2022-10-01                                           */
/*                                                               */
/*****************************************************************/

#ifndef ActuatorMap_HybridUUV_HEADER
#define ActuatorMap_HybridUUV_HEADER

#include "MOOS/libMOOS/Thirdparty/AppCasting/AppCastingMOOSApp.h"
#include "lamss/lib_lamss_protobuf/hybrid_uuv_frontseat.pb.h"
#include "goby/moos/moos_protobuf_helpers.h"

class ActuatorMap_Glider : public AppCastingMOOSApp
{
 public:
   ActuatorMap_Glider();
   ~ActuatorMap_Glider();

 protected: // Standard MOOSApp functions to overload
   bool OnNewMail(MOOSMSG_LIST &NewMail);
   bool Iterate();
   bool OnConnectToServer();
   bool OnStartUp();

 protected: // Standard AppCastingMOOSApp function to overload
   bool buildReport();

 protected:
   void registerVariables();

   void handle_control_cmd(double rcvd_time, const lamss::hybrid_uuv::protobuf::ControlCommand& cmd_in_);
   void handle_corrected_imu_data(double rcvd_time, const lamss::hybrid_uuv::protobuf::EulerAngles& imu_);
   void handle_glider_mode(bool glider_mode_active);
   void map_to_gliding_actuators();
   void map_to_propelled_actuators();
   void map_to_buoyancy_control_actuators();

 private: // Configuration variables
 
 bool m_enable_buoyancy_control      = false;

 bool m_glide_mode_enable_rudder     = true;
 bool m_glide_mode_enable_wgt_roll   = false;
 bool m_glide_mode_enable_wgt_shft   = false;
 bool m_glide_mode_enable_trim_tnk   = true;
 bool m_glide_mode_enable_elv        = false;
 bool m_glide_mode_enable_cnrd       = false;
 bool m_glide_mode_enable_tt_list    = false;
 
 bool m_prop_mode_enable_diff_thrust = false;
 bool m_prop_mode_disable_diff_thrust_at_zero_des_spd = false;
 bool m_prop_mode_enable_rudder      = true;
 bool m_prop_mode_enable_elv         = true;
 bool m_prop_mode_enable_cnrd        = false;

 enum TT_ARRANGEMENT
 {
   UNKNOWN           = 0,
   FWD_AFT           = 1,
   FWD_AFT_PORT_STBD = 2, 
 };
 TT_ARRANGEMENT m_tt_arrangement;
 
 enum TANK_TYPE
 {
   VARIABLE_WEIGHT     = 1,
   VARIABLE_BUOYANCY   = 2, 
 };
 TANK_TYPE m_tt_type;
 TANK_TYPE m_mbt_type;

 double m_rud_limit           = 20;
 double m_elv_limit           = 20;
 double m_cnrd_limit          = 20;
 double m_zero_offset_upper_rud     = 0;
 double m_zero_offset_lower_rud     = 0;
 double m_zero_offset_port_elv      = 0;
 double m_zero_offset_stbd_elv      = 0;
 double m_zero_offset_port_cnrd     = 0;
 double m_zero_offset_stbd_cnrd     = 0;
 bool   m_enable_roll_comp_fins     = false;
 
 double m_wgt_shft_lat_limit  = 0.2;
 double m_wgt_shft_axl_limit  = 0.3;
 
 struct BUOYANCY_ENGINE_LIMIT
 {
   double max_wgt     = 0.8; // in kg
   double min_wgt     = 0.0; // in kg
   double neutral_wgt = 0.4; // in kg
 };
 BUOYANCY_ENGINE_LIMIT m_fwd_tt;
 BUOYANCY_ENGINE_LIMIT m_aft_tt;
 BUOYANCY_ENGINE_LIMIT m_mbt;
 BUOYANCY_ENGINE_LIMIT m_fwd_port_tt;
 BUOYANCY_ENGINE_LIMIT m_fwd_stbd_tt;
 BUOYANCY_ENGINE_LIMIT m_aft_port_tt;
 BUOYANCY_ENGINE_LIMIT m_aft_stbd_tt;
 
 double m_trim_limit = 0.1; // in kg
 double m_list_limit = 0.1; // in kg
    
 double m_thrust_max          = 100;
 double m_thrust_min          = 0;
 double m_diff_thrust_limit   = 50;
 
 double m_desd_buoyancy_max           = 10;
 double m_desd_buoyancy_min           = -10;
 double m_desd_buoyancy_neutral       = 0;
 
 unsigned int m_act_id_prop           = 21;
 unsigned int m_act_id_top_rud        = 22;
 unsigned int m_act_id_btm_rud        = 23;
 unsigned int m_act_id_port_elv       = 24;
 unsigned int m_act_id_stbd_elv       = 25;
 unsigned int m_act_id_moving_w_axial = 26;
 unsigned int m_act_id_moving_w_latrl = 27;
 unsigned int m_act_id_fwd_tt         = 28;
 unsigned int m_act_id_aft_tt         = 29;
 unsigned int m_act_id_mbt            = 30;
 unsigned int m_act_id_port_thrust    = 31;
 unsigned int m_act_id_stbd_thrust    = 32;
 unsigned int m_act_id_fwd_port_tt    = 33;
 unsigned int m_act_id_fwd_stbd_tt    = 34;
 unsigned int m_act_id_aft_port_tt    = 35;
 unsigned int m_act_id_aft_stbd_tt    = 36;
 unsigned int m_act_id_stbd_cnrd      = 37;
 unsigned int m_act_id_port_cnrd      = 38;
 
 
 double m_pump_rate_fwd_tt            = 500; // in kg/s
 double m_pump_rate_aft_tt            = 500; // in kg/s
 double m_pump_rate_fwd_port_tt       = 500; // in kg/s
 double m_pump_rate_fwd_stbd_tt       = 500; // in kg/s
 double m_pump_rate_aft_port_tt       = 500; // in kg/s
 double m_pump_rate_aft_stbd_tt       = 500; // in kg/s
 double m_pump_rate_mbt               = 500; // in kg/s

 private: // State variables
 
 struct POSE
   {
       double roll    = 0;
       double pitch   = 0;
       double heading = 0;
   };
 POSE m_current_pose;

 double m_corrective_roll     = 0;
 double m_corrective_heading  = 0;
 double m_corrective_pitch    = 0;
 double m_corrective_depth    = 0;
 double m_corrective_speed    = 0;
 double m_desired_glide_angle = 0;
 double m_desired_buoyancy    = 0;

 double m_cmd_wgt_shft_axial  = 0;
 double m_cmd_wgt_shft_latrl  = 0;
 double m_cmd_fwd_trim_tnk    = 0;
 double m_cmd_aft_trim_tnk    = 0;
 double m_cmd_fwd_port_trim_t = 0;
 double m_cmd_fwd_stbd_trim_t = 0;
 double m_cmd_aft_port_trim_t = 0;
 double m_cmd_aft_stbd_trim_t = 0;
 
 double m_cmd_bmt             = 0;
 
 
 unsigned int m_glider_mode_id = 2;
 unsigned int m_prop_mode_id   = 1;
 unsigned int m_current_mode_id= 1;
 
 double m_cmd_rud_up_angle          = 0;
 double m_cmd_rud_lo_angle          = 0;
 double m_cmd_elv_stbd_angle        = 0;
 double m_cmd_elv_port_angle        = 0;
 double m_cmd_rud_up_state          = 0;
 double m_cmd_rud_lo_state          = 0;
 double m_cmd_elv_stbd_state        = 0;
 double m_cmd_elv_port_state        = 0;
 double m_thruster_percentage_main  = 0;
 double m_thruster_percentage_port  = 0;
 double m_thruster_percentage_stbd  = 0;
 double m_cmd_cnrd_port_angle       = 0;
 double m_cmd_cnrd_stbd_angle       = 0;
 double m_cmd_cnrd_port_state       = 0;
 double m_cmd_cnrd_stbd_state       = 0;

};

#endif
