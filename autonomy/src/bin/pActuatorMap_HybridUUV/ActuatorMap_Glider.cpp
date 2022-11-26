/*****************************************************************/
/*    NAME: Supun Randeni                                        */
/*    ORGN: Dept of Mechanical Engineering, MIT, Cambridge MA    */
/*    FILE: ActuatorMap_Glider.cpp                               */
/*    DATE: 2022-10-01                                           */
/*****************************************************************/

#include <iterator>
#include "MBUtils.h"
#include "ACTable.h"
#include "ActuatorMap_Glider.h"

using namespace std;

//---------------------------------------------------------
// Constructor()

ActuatorMap_Glider::ActuatorMap_Glider()
{
}

//---------------------------------------------------------
// Destructor

ActuatorMap_Glider::~ActuatorMap_Glider()
{
}

//---------------------------------------------------------
// Procedure: OnNewMail()

bool ActuatorMap_Glider::OnNewMail(MOOSMSG_LIST &NewMail)
{
  AppCastingMOOSApp::OnNewMail(NewMail);

  MOOSMSG_LIST::iterator p;
  for(p=NewMail.begin(); p!=NewMail.end(); p++) {
    CMOOSMsg &msg = *p;
    string key   = msg.GetKey();
    double dval  = msg.GetDouble();


    if (key == "CONTROL_COMMAND") {
      lamss::hybrid_uuv::protobuf::Frontseat raw_msg_;
      parse_for_moos(msg.GetString(), &raw_msg_);
      if (raw_msg_.has_control_cmd()){
        handle_control_cmd(raw_msg_.time(), raw_msg_.control_cmd());
      }
    }
    else if (key == "CORRECTED_IMU_DATA") {
      lamss::hybrid_uuv::protobuf::Frontseat raw_msg_;
      parse_for_moos(msg.GetString(), &raw_msg_);
      if (raw_msg_.has_euler_angles()){
        handle_corrected_imu_data(raw_msg_.time(), raw_msg_.euler_angles());
      }
    }
    else if (key == "GLIDER_MODE") { 
      if (tolower(msg.GetString())=="active")
        handle_glider_mode(true);
      else
        handle_glider_mode(false);
    }

     else if(key != "APPCAST_REQ") // handled by AppCastingMOOSApp
       reportRunWarning("Unhandled Mail: " + key);
   }

   return(true);
}

//---------------------------------------------------------
// Procedure: OnConnectToServer()

bool ActuatorMap_Glider::OnConnectToServer()
{
   registerVariables();
   return(true);
}

//---------------------------------------------------------
// Procedure: Iterate()
//            happens AppTick times per second

bool ActuatorMap_Glider::Iterate()
{
  AppCastingMOOSApp::Iterate();

  // First set all commands to zero
  m_cmd_rud_up_state        = 0;
  m_cmd_rud_lo_state        = 0;
  m_cmd_elv_stbd_state      = 0;
  m_cmd_elv_port_state      = 0;
  m_cmd_rud_up_angle        = 0;
  m_cmd_rud_lo_angle        = 0;
  m_cmd_elv_stbd_angle      = 0;
  m_cmd_elv_port_angle      = 0;
  m_thruster_percentage_main= 0;
  m_thruster_percentage_port  = 0;
  m_thruster_percentage_stbd  = 0;
  
  m_cmd_wgt_shft_latrl      = 0;
  m_cmd_wgt_shft_axial      = 0;
  m_cmd_fwd_trim_tnk        = m_fwd_tt_neutral_wgt;
  m_cmd_aft_trim_tnk        = m_aft_tt_neutral_wgt;
  m_cmd_bmt                 = m_mbt_neutral_wgt;
  
  // Map to actuators according to the mode
  if (m_current_mode_id==m_prop_mode_id) {
    // Mapping and mixing control commands to propelled mode actuators
    map_to_propelled_actuators();
    
  } else if (m_current_mode_id==m_glider_mode_id){
    // Mapping and mixing control commands to gliding actuators
    map_to_gliding_actuators();
  }
  
  
  // Publishing as a protobuf message
  lamss::hybrid_uuv::protobuf::Frontseat act_data_;
  act_data_.set_time(MOOSTime());
  
  act_data_.mutable_actuator_data()->set_stbd_elevator_angle(-m_cmd_elv_stbd_angle); 
  act_data_.mutable_actuator_data()->set_port_elevator_angle(-m_cmd_elv_port_angle);
        // Since Morpheus elev positive values pitched the nose down
  act_data_.mutable_actuator_data()->set_upper_rudder_angle(m_cmd_rud_up_angle);
  act_data_.mutable_actuator_data()->set_lower_rudder_angle(m_cmd_rud_lo_angle);
  act_data_.mutable_actuator_data()->set_upper_rudder_state(m_cmd_rud_up_state);
  act_data_.mutable_actuator_data()->set_lower_rudder_state(m_cmd_rud_lo_state);
  act_data_.mutable_actuator_data()->set_stbd_elevator_state(-m_cmd_elv_stbd_state);
  act_data_.mutable_actuator_data()->set_port_elevator_state(-m_cmd_elv_port_state);
  act_data_.mutable_actuator_data()->set_thrust_percentage(m_thruster_percentage_main);
  
  // if (m_enable_rudder){
  //   act_data_.mutable_actuator_data()->set_upper_rudder_angle(m_cmd_rud_up_angle);
  //   act_data_.mutable_actuator_data()->set_lower_rudder_angle(m_cmd_rud_lo_angle);
  // }
  if (m_enable_wgt_roll){
    act_data_.mutable_actuator_data()->set_weight_pos_lateral(m_cmd_wgt_shft_latrl);
  }
  if (m_enable_wgt_shft){
    act_data_.mutable_actuator_data()->set_weight_pos_axial(m_cmd_wgt_shft_axial);
  }
  if (m_enable_trim_tnk){
    act_data_.mutable_actuator_data()->set_fwd_trim_tank_wgt(m_cmd_fwd_trim_tnk);
    act_data_.mutable_actuator_data()->set_aft_trim_tank_wgt(m_cmd_aft_trim_tnk);
  } else {
    act_data_.mutable_actuator_data()->set_buoyancy_tank_wgt(m_cmd_bmt);
  }
  std::string serialized;
  serialize_for_moos(&serialized,act_data_);
  
  Notify("LOG_ACTUATOR_DATA", serialized);
  
  // Publishing as a VECTORS ACTUATOR_DATA message, so that it will be ingested by
  // the uSimUnderseaVehicle
  
  // =========================================
  // Actuator ID table for VECTORS (uSimUnderseaVehicle)
  // -----------------------------------------
  // ID  |  ACTUATOR
  // --- | --------------
  // #0  | propeller
  // #1  | Upper rudder (Positive increased hdg)
  // #2  | Lower rudder (Positive increased hdg)
  // #3  | port elevator (Positive pitches the nose down)
  // #4  | stbd elevator (Positive pitches the nose down)
  // #5  | forward morphing fins - top
  // #6  | forward morphing fins - bottom
  // #7  | stern morphing fins - top
  // #8  | stern morphing fins - bottom
  // #9  | moving-weight position - axial (for pitching)
  // #10 | moving-weight position - lateral (for rolling)
  // #11 | forward trim tank
  // #12 | aft trim tank
  // #13 | buoyancy tank (mbt)
  // #15 | port wing (non actuated)
  // #16 | stbd wing (non actuated) 
  // #17 | port thruster 
  // #18 | stbd thruster
  // =========================================
  
  lamss::hybrid_uuv::protobuf::Sim usimuv_act_;
  usimuv_act_.set_time(MOOSTime());
  usimuv_act_.set_platform_id(1);
  lamss::hybrid_uuv::protobuf::ACTUATOR2* actuator_;
  
  // #0 -> Prop
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("prop");
  actuator_->set_actuator_id(m_act_id_prop);
  actuator_->set_rpm(m_thruster_percentage_main);
  
  // #1 -> Upper rudder
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("up_rud");
  actuator_->set_actuator_id(m_act_id_top_rud);
  actuator_->set_angle(m_cmd_rud_up_angle);
  
  // #2 -> Lower rudder
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("low_rud");
  actuator_->set_actuator_id(m_act_id_btm_rud);
  actuator_->set_angle(m_cmd_rud_lo_angle);

  // #3 -> Port elevator
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("port_elv");
  actuator_->set_actuator_id(m_act_id_port_elv);
  actuator_->set_angle(-m_cmd_elv_port_angle);

  // #4 -> STBD elevator
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("stbd_elv");
  actuator_->set_actuator_id(m_act_id_stbd_elv);
  actuator_->set_angle(-m_cmd_elv_stbd_angle);

  // #9 -> moving-weight position - axial (for pitching)
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("wgt_shft_lateral");
  actuator_->set_actuator_id(m_act_id_moving_w_latrl);
  actuator_->set_yg(m_cmd_wgt_shft_latrl);

  // #10 -> moving-weight position - lateral (for rolling)
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("wgt_shft_axial");
  actuator_->set_actuator_id(m_act_id_moving_w_axial);
  actuator_->set_xg(m_cmd_wgt_shft_axial);

  // #11 -> forward trim tank
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("fwd_trim_tank");
  actuator_->set_actuator_id(m_act_id_fwd_tt);
  actuator_->set_mass(m_cmd_fwd_trim_tnk);
  actuator_->set_mass_rate(500);

  // #12 -> aft trim tank
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("aft_trim_tank");
  actuator_->set_actuator_id(m_act_id_aft_tt);
  actuator_->set_mass(m_cmd_aft_trim_tnk);
  actuator_->set_mass_rate(500);

  // #13 -> buoyancy tank
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("buoyancy_tank");
  actuator_->set_actuator_id(m_act_id_mbt);
  actuator_->set_mass(m_cmd_bmt);
  actuator_->set_mass_rate(500);
  
  // #13 -> buoyancy tank
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("port_thrust");
  actuator_->set_actuator_id(m_act_id_port_thrust);
  actuator_->set_rpm(m_thruster_percentage_port);
  
  // #13 -> buoyancy tank
  actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
  actuator_->set_actuator_name("stbd_thrust");
  actuator_->set_actuator_id(m_act_id_stbd_thrust);
  actuator_->set_rpm(m_thruster_percentage_stbd);
  
  std::string serialized2;
  serialize_for_moos(&serialized2,usimuv_act_);

  Notify("ACTUATOR_DATA", serialized2);


  AppCastingMOOSApp::PostReport();
  return(true);
}

//---------------------------------------------------------
// Procedure: OnStartUp()
//            happens before connection is open

bool ActuatorMap_Glider::OnStartUp()
{
  AppCastingMOOSApp::OnStartUp();

  STRING_LIST sParams;
  m_MissionReader.EnableVerbatimQuoting(false);
  if(!m_MissionReader.GetConfiguration(GetAppName(), sParams))
    reportConfigWarning("No config block found for " + GetAppName());

  STRING_LIST::iterator p;
  for(p=sParams.begin(); p!=sParams.end(); p++) {
    string orig  = *p;
    string line  = *p;
    string param = tolower(biteStringX(line, '='));
    string value = line;

    bool handled = false;
    if(param == "glide_mode_enable_rudder") {
      handled = setBooleanOnString(m_enable_rudder, value);
    }
    else if(param == "glide_mode_enable_weight_roll") {
      handled = setBooleanOnString(m_enable_wgt_roll, value);
    }
    else if(param == "glide_mode_enable_weight_shift") {
      handled = setBooleanOnString(m_enable_wgt_shft, value);
    }
    else if(param == "glide_mode_enable_trim_tanks") {
      handled = setBooleanOnString(m_enable_trim_tnk, value);
    }
    else if(param == "prop_mode_enable_differential_thrust") {
      handled = setBooleanOnString(m_prop_mode_enable_diff_thrust, value);
    }
    else if(param == "prop_mode_enable_rudder") {
      handled = setBooleanOnString(m_prop_mode_enable_rudder, value);
    }
    else if(param == "rudder_limit") {
      handled = setDoubleOnString(m_rud_limit, value);
    }
    else if(param == "elevator_limit") {
      handled = setDoubleOnString(m_elv_limit, value);
    }
    else if(param == "thrust_percentage_max") {
      handled = setDoubleOnString(m_thrust_max, value);
    }
    else if(param == "thrust_percentage_min") {
      handled = setDoubleOnString(m_thrust_min, value);
    }
    else if(param == "differential_thrust_percentage_limit") {
      handled = setDoubleOnString(m_diff_thrust_limit, value);
    }
    else if(param == "zero_offset_upper_rudder") {
      handled = setDoubleOnString(m_zero_offset_upper_rud, value);
    }
    else if(param == "zero_offset_lower_rudder") {
      handled = setDoubleOnString(m_zero_offset_lower_rud, value);
    }
    else if(param == "zero_offset_port_elevator") {
      handled = setDoubleOnString(m_zero_offset_port_elv, value);
    }
    else if(param == "zero_offset_stbd_elevator") {
      handled = setDoubleOnString(m_zero_offset_stbd_elv, value);
    }
    else if(param == "enable_roll_compensated_fins") {
      handled = setBooleanOnString(m_enable_roll_comp_fins, value);
    }
    else if(param == "weight_shift_limit_lateral") {
      handled = setDoubleOnString(m_wgt_shft_lat_limit, value);
    }
    else if(param == "weight_shift_limit_axial") {
      handled = setDoubleOnString(m_wgt_shft_axl_limit, value);
    }
    else if(param == "fwd_trim_tank_max") {
      handled = setDoubleOnString(m_fwd_tt_max_wgt, value);
    }
    else if(param == "fwd_trim_tank_min") {
      handled = setDoubleOnString(m_fwd_tt_min_wgt, value);
    }
    else if(param == "fwd_trim_tank_neutral") {
      handled = setDoubleOnString(m_fwd_tt_neutral_wgt, value);
    }
    else if(param == "aft_trim_tank_max") {
      handled = setDoubleOnString(m_aft_tt_max_wgt, value);
    }
    else if(param == "aft_trim_tank_min") {
      handled = setDoubleOnString(m_aft_tt_min_wgt, value);
    }
    else if(param == "aft_trim_tank_neutral") {
      handled = setDoubleOnString(m_aft_tt_neutral_wgt, value);
    }
    else if(param == "trim_limit") {
      handled = setDoubleOnString(m_trim_limit, value);
    }
    else if(param == "main_ballast_tank_max") {
      handled = setDoubleOnString(m_mbt_max_wgt, value);
    }
    else if(param == "main_ballast_tank_min") {
      handled = setDoubleOnString(m_mbt_min_wgt, value);
    }
    else if(param == "main_ballast_tank_neutral") {
      handled = setDoubleOnString(m_mbt_neutral_wgt, value);
    }
    else if(param == "glider_mode_id") {
      handled = setUIntOnString(m_glider_mode_id, value);
    }
    else if(param == "propelled_mode_id") {
      handled = setUIntOnString(m_prop_mode_id, value);
    }
    
    else if(param == "actuator_id_main_propeller") {
      handled = setUIntOnString(m_act_id_prop, value);
    }
    else if(param == "actuator_id_top_rudder") {
      handled = setUIntOnString(m_act_id_top_rud, value);
    }
    else if(param == "actuator_id_bottom_rudder") {
      handled = setUIntOnString(m_act_id_btm_rud, value);
    }
    else if(param == "actuator_id_port_elevator") {
      handled = setUIntOnString(m_act_id_port_elv, value);
    }
    else if(param == "actuator_id_stbd_elevator") {
      handled = setUIntOnString(m_act_id_stbd_elv, value);
    }
    else if(param == "actuator_id_axial_moving_weight") {
      handled = setUIntOnString(m_act_id_moving_w_axial, value);
    }
    else if(param == "actuator_id_lateral_moving_weight") {
      handled = setUIntOnString(m_act_id_moving_w_latrl, value);
    }
    else if(param == "actuator_id_fwd_trimtank") {
      handled = setUIntOnString(m_act_id_fwd_tt, value);
    }
    else if(param == "actuator_id_aft_trimtank") {
      handled = setUIntOnString(m_act_id_aft_tt, value);
    }
    else if(param == "actuator_id_main_ballast_tank") {
      handled = setUIntOnString(m_act_id_mbt, value);
    }
    else if(param == "actuator_id_port_thruster") {
      handled = setUIntOnString(m_act_id_port_thrust, value);
    }
    else if(param == "actuator_id_stbd_thruster") {
      handled = setUIntOnString(m_act_id_stbd_thrust, value);
    }
    
    if(!handled)
      reportUnhandledConfigWarning(orig);

  }

  registerVariables();
  return(true);
}

//---------------------------------------------------------
// Procedure: registerVariables()

void ActuatorMap_Glider::registerVariables()
{
  AppCastingMOOSApp::RegisterVariables();
  Register("CONTROL_COMMAND", 0);
  Register("CORRECTED_IMU_DATA", 0);
  Register("GLIDER_MODE", 0);
}

//---------------------------------------------------------
// Handle CONTROL_COMMAND data
void ActuatorMap_Glider::handle_control_cmd(double rcvd_time,
  const lamss::hybrid_uuv::protobuf::ControlCommand& cntl_cmd)
{
  if (cntl_cmd.has_corrective_roll()){
    if (!std::isnan(cntl_cmd.corrective_roll()))
      m_corrective_roll     = cntl_cmd.corrective_roll();
  }
  if (cntl_cmd.has_corrective_pitch()){
    if (!std::isnan(cntl_cmd.corrective_pitch()))
      m_corrective_pitch    = cntl_cmd.corrective_pitch(); // Positive corrective pitches nose up
  }
  if (cntl_cmd.has_corrective_depth()){
    if (!std::isnan(cntl_cmd.corrective_depth()))
      m_corrective_depth    = cntl_cmd.corrective_depth();
  }
  if (cntl_cmd.has_corrective_heading()){
    if (!std::isnan(cntl_cmd.corrective_heading()))
      m_corrective_heading  = cntl_cmd.corrective_heading();
  }
  if (cntl_cmd.has_corrective_speed()){
    if (!std::isnan(cntl_cmd.corrective_speed()))
      m_corrective_speed    = cntl_cmd.corrective_speed();
  }
  if (cntl_cmd.desired_course().has_desired_pitch()){
    if (!std::isnan(cntl_cmd.desired_course().desired_pitch()))
      m_desired_glide_angle = cntl_cmd.desired_course().desired_pitch();
  }
}

//---------------------------------------------------------
// Handle CORRECTED_IMU_DATA data
void ActuatorMap_Glider::handle_corrected_imu_data(double rcvd_time,
  const lamss::hybrid_uuv::protobuf::EulerAngles& corr_imu_)
{
  if (corr_imu_.has_roll()){
    if (!std::isnan(corr_imu_.roll()))
      m_current_pose.roll     = corr_imu_.roll();
  }
  if (corr_imu_.has_pitch()){
    if (!std::isnan(corr_imu_.pitch()))
      m_current_pose.pitch    = corr_imu_.pitch();
  }
  if (corr_imu_.has_heading()){
    if (!std::isnan(corr_imu_.heading()))
      m_current_pose.heading  = corr_imu_.heading();
  }
}

//---------------------------------------------------------
// Handle glider mode active/inactive
void ActuatorMap_Glider::handle_glider_mode(bool glider_mode_active)
{
  if (glider_mode_active){
    m_current_mode_id = m_glider_mode_id;
    
    // Publish VEHICLE_MODE for pControlEngine_Vlamss
    lamss::hybrid_uuv::protobuf::Frontseat veh_mode_;
    veh_mode_.set_time(MOOSTime());
    veh_mode_.mutable_vehicle_mode()->set_mode_id(m_glider_mode_id);
    veh_mode_.mutable_vehicle_mode()->set_mode_name("gliding");
    veh_mode_.mutable_vehicle_mode()->set_use_pitch_commands(true);
    std::string serialized;
    serialize_for_moos(&serialized,veh_mode_);
    Notify("VEHICLE_MODE",serialized);
  }
  else{
    m_current_mode_id = m_prop_mode_id;
    
    // Publish VEHICLE_MODE for pControlEngine_Vlamss
    lamss::hybrid_uuv::protobuf::Frontseat veh_mode_;
    veh_mode_.set_time(MOOSTime());
    veh_mode_.mutable_vehicle_mode()->set_mode_id(m_prop_mode_id);
    veh_mode_.mutable_vehicle_mode()->set_mode_name("propelled");
    veh_mode_.mutable_vehicle_mode()->set_use_pitch_commands(false);
    std::string serialized;
    serialize_for_moos(&serialized,veh_mode_);
    Notify("VEHICLE_MODE",serialized);
  }  
}

//---------------------------------------------------------
// Map and mix control commands to gliding mode actuators
void ActuatorMap_Glider::map_to_gliding_actuators()
{
  // -------------------------------------------------------------
  // Notes:
  //                    |
  //                    | Flow velocity (zdot)
  //                    |
  //                    V
  //
  //             /\
  //              \ u (surge velocity in body fixed)
  //               \
  //               __
  //               \ \         |
  //                \ \        |
  //                 \ \ alpha | ^
  //    <--- L_earth  \ \      | | zdot
  //                   \ \     | |
  //                    \ \    |
  //         pitch angle \_\   |
  // ___________(theta)________|
  //
  //     <-- xdot
  //
  //     L_bodyFixed = Cl*0.5*rho*A* zdot^2
  //     L_earth     = Cl*0.5*rho*A* zdot^2 * sin(theta)
  //     zdot        = Fn(buoyancy)
  //     xdot        = Fn(L_earth)
  //     u           = hypot(zdot, xdot) = Fn(buoyancy, sin(theta))
  // i.e. in order to gain speed (whetehr u or xdot), a pitch angle towards the
  //      heavier and lighter direction is required.
  //       i.e. +ve or -ve buoyancy should be proportional to the pitch
  //            angle (a.k.a glide angle) command to maintain a smooth spd transition
  //
  // Actuators:
  //    1. Buoyancy positive/negative
  //    2. Battery Pack fwd/aft to pitch
  //    3. Battery Pack roll to turn
  // -------------------------------------------------------------

  // -------------------------------------------------------------
  // HEADING CORRECTIVE MIXING
  if (m_enable_rudder && !m_enable_wgt_roll){
    // Rudder only
    m_cmd_rud_up_angle    = m_corrective_heading; // +ve rudder will increase hdg
    m_cmd_rud_lo_angle    = m_corrective_heading; // +ve rudder will increase hdg
  }

  if (m_enable_wgt_roll && !m_enable_rudder){
    // Roll-to-turn only
    m_cmd_wgt_shft_latrl  = m_corrective_heading; // +ve axial shift will roll to stbd
  }
  
  if (m_enable_rudder && m_enable_wgt_roll){
    // Both rudder and roll-to-turn (r2t) are enabled
    double rud_ratio      = m_rud_limit/(m_rud_limit+m_wgt_shft_lat_limit);
    double r2t_ratio      = m_wgt_shft_lat_limit/(m_rud_limit+m_wgt_shft_lat_limit);
    
    m_cmd_rud_up_angle    = m_corrective_heading*rud_ratio; // +ve rudder will increase hdg
    m_cmd_rud_lo_angle    = m_corrective_heading*rud_ratio; // +ve rudder will increase hdg
    m_cmd_wgt_shft_latrl  = m_corrective_heading*r2t_ratio; // +ve axial shift will roll to stbd
  }
  
  // -------------------------------------------------------------
  // SPEED CORRECTIVE MIXING
  double tt_weight_diff = 0;
  if (m_desired_glide_angle>0){    // Assuming +ve glide angle pitched the nose up
    // vehicle is supposed to glide up, empty the tanks to reduce the weight
    tt_weight_diff      = -m_corrective_speed;
  }
  else {
    // vehicle is supposed to glide down, fill the tanks to increase weight
    tt_weight_diff      = m_corrective_speed;
  }

  // -------------------------------------------------------------
  // PITCH CORRECTIVE MIXING (GLIDE ANGLE)
  double fwd_tt_diff      = 0;
  double aft_tt_diff      = 0;
  if (m_enable_wgt_shft && !m_enable_trim_tnk){
    // weight shift only
    m_cmd_wgt_shft_axial  = m_corrective_pitch; // +ve moves weight further aft, pitching nose up
  }
  
  if (m_enable_trim_tnk && !m_enable_wgt_shft){
    // trim tanks only
    fwd_tt_diff           = -m_corrective_pitch; // +ve will increase the water volume
    // fwd_tt_diff           = vclip(fwd_tt_diff,-m_trim_tnk_limit,m_trim_tnk_limit);
    
    aft_tt_diff           = m_corrective_pitch;  // +ve will increase the water volume
    // aft_tt_diff           = vclip(aft_tt_diff,-m_trim_tnk_limit,m_trim_tnk_limit);
  }
  
  if (m_enable_wgt_shft && m_enable_trim_tnk){
    // Both weight shift and trim enable_trim_tanks
    double wgt_shft_range = m_wgt_shft_axl_limit*2;
    double fwd_tt_range   = m_fwd_tt_max_wgt-m_fwd_tt_min_wgt;
    double aft_tt_range   = m_aft_tt_max_wgt-m_aft_tt_min_wgt;
    double wgt_shft_ratio = wgt_shft_range/(wgt_shft_range+fwd_tt_range+aft_tt_range);
    double fwd_tt_ratio   = fwd_tt_range/(wgt_shft_range+fwd_tt_range+aft_tt_range);
    double aft_tt_ratio   = aft_tt_range/(wgt_shft_range+fwd_tt_range+aft_tt_range);
  
    m_cmd_wgt_shft_axial  = m_corrective_pitch*wgt_shft_ratio; // +ve moves weight further aft,
                                                              //  pitching nose up
    fwd_tt_diff           = -m_corrective_pitch*fwd_tt_ratio; // +ve will increase the water vol
    aft_tt_diff           =  m_corrective_pitch*aft_tt_ratio;  // +ve will increase the water vol 
  }
  
  // -------------------------------------------------------------
  // MIXING SPEED AND GLIDE ANGLE (PITCH)
  if (m_enable_trim_tnk){
    // If trim tanks are enabled
    // Apply trim diff limit
    fwd_tt_diff             = vclip(fwd_tt_diff,   -m_trim_limit,     m_trim_limit);
    aft_tt_diff             = vclip(aft_tt_diff,   -m_trim_limit,     m_trim_limit);
    
    m_cmd_fwd_trim_tnk      = m_fwd_tt_neutral_wgt + tt_weight_diff + fwd_tt_diff;
    m_cmd_aft_trim_tnk      = m_aft_tt_neutral_wgt + tt_weight_diff + aft_tt_diff;
  } else {
    // Otherwise, only main ballast tanks (main buoyancy engine) is enabled
    m_cmd_bmt               = m_mbt_neutral_wgt + tt_weight_diff;
  }
  
  // -------------------------------------------------------------
  // APPLYING ACTUATOR LIMITS
  
  // For heading control
  m_cmd_rud_up_angle      = vclip(m_cmd_rud_up_angle, -m_rud_limit, m_rud_limit);
  m_cmd_rud_lo_angle      = vclip(m_cmd_rud_lo_angle, -m_rud_limit, m_rud_limit);
  m_cmd_rud_up_state      = m_cmd_rud_up_angle/m_rud_limit;
  m_cmd_rud_lo_state      = m_cmd_rud_lo_angle/m_rud_limit;
  
  m_cmd_wgt_shft_latrl    = vclip(m_cmd_wgt_shft_latrl,-m_wgt_shft_lat_limit,m_wgt_shft_lat_limit);
  
  // For speed and glide angle control
  m_cmd_wgt_shft_axial    = vclip(m_cmd_wgt_shft_axial,-m_wgt_shft_axl_limit, m_wgt_shft_axl_limit);
  m_cmd_fwd_trim_tnk      = vclip(m_cmd_fwd_trim_tnk,   m_fwd_tt_min_wgt,     m_fwd_tt_max_wgt);
  m_cmd_aft_trim_tnk      = vclip(m_cmd_aft_trim_tnk,   m_aft_tt_min_wgt,     m_aft_tt_max_wgt);
  m_cmd_bmt               = vclip(m_cmd_bmt,            m_mbt_min_wgt,        m_mbt_max_wgt);
}






//---------------------------------------------------------
// Map and mix control commands to propelled mode actuators
void ActuatorMap_Glider::map_to_propelled_actuators()
{
  // -------------------------------------------------------------
  // SPEED MIXING
  double thrust_speed = 0;
  if (m_prop_mode_enable_diff_thrust){
    thrust_speed                = m_corrective_speed;
  }
  else {
    // Single main prop
    m_thruster_percentage_main  = m_corrective_speed;
  }
  
  // -------------------------------------------------------------
  // PROP - RUDDER MIXING
  double rudder_      = 0;
  double thrust_port  = 0; double thrust_stbd = 0;
  if (m_prop_mode_enable_rudder && !m_prop_mode_enable_diff_thrust){
    // Rudder Only
    rudder_     = m_corrective_heading;
  }
  if (!m_prop_mode_enable_rudder && m_prop_mode_enable_diff_thrust){
    // Diff thrust only
    rudder_     = 0;
    thrust_port = thrust_speed + vclip(m_corrective_heading, -m_diff_thrust_limit, m_diff_thrust_limit);
    thrust_stbd = thrust_speed + vclip(-m_corrective_heading, -m_diff_thrust_limit, m_diff_thrust_limit);
    
  }
  if (m_prop_mode_enable_rudder && m_prop_mode_enable_diff_thrust){
    // Both rudder and diff thrust
    double rud_ratio  = m_rud_limit/(m_rud_limit+m_diff_thrust_limit*2);
    double diff_ratio = m_diff_thrust_limit*2/(m_rud_limit+m_diff_thrust_limit*2);
    
    rudder_     = m_corrective_heading*rud_ratio;
    thrust_port = thrust_speed + 
                diff_ratio * vclip(m_corrective_heading, -m_diff_thrust_limit, m_diff_thrust_limit);
    thrust_stbd = thrust_speed + 
                diff_ratio * vclip(-m_corrective_heading, -m_diff_thrust_limit, m_diff_thrust_limit);
  }  
  
  // -------------------------------------------------------------
  // CONTROL MIXING
  double publishing_rudder  = 0;
  double publishing_elv     = 0;
  
  double cmd_rud_up         = 0;
  double cmd_rud_lo         = 0;
  double cmd_elv_port       = 0;
  double cmd_elv_stbd       = 0;
  
  if (m_enable_roll_comp_fins)
  {
    // Control mixing with roll compensation + roll correction
    cmd_rud_up   = rudder_ * cos(m_current_pose.roll * M_PI/180) -
      m_corrective_pitch * sin(m_current_pose.roll * M_PI/180) + m_corrective_roll;

    cmd_rud_lo   = rudder_ * cos(m_current_pose.roll * M_PI/180) -
      m_corrective_pitch * sin(m_current_pose.roll * M_PI/180) - m_corrective_roll;

    cmd_elv_port = rudder_ * sin(m_current_pose.roll * M_PI/180) +
      m_corrective_pitch * cos(m_current_pose.roll * M_PI/180) - m_corrective_roll;

    cmd_elv_stbd = rudder_ * sin(m_current_pose.roll * M_PI/180) +
      m_corrective_pitch * cos(m_current_pose.roll * M_PI/180) + m_corrective_roll;

    // Only roll compensation
    publishing_rudder       = rudder_ * cos(m_current_pose.roll * M_PI/180) -
            m_corrective_pitch * sin(m_current_pose.roll * M_PI/180);
    publishing_elv          = rudder_ * sin(m_current_pose.roll * M_PI/180) +
      m_corrective_pitch * cos(m_current_pose.roll * M_PI/180);
  }
  else {
    // Without roll compensation, only roll correction
    // Heading and roll control mixing
    cmd_rud_up              = rudder_ + m_corrective_roll;
    cmd_rud_lo              = rudder_ - m_corrective_roll;
    publishing_rudder       = rudder_;
    // depth and pitch control with roll mixing
    cmd_elv_stbd            = m_corrective_pitch + m_corrective_roll;
    cmd_elv_port            = m_corrective_pitch - m_corrective_roll;
    publishing_elv          = m_corrective_pitch;
  }
  // ----------------------------
  
  // SETTING UP ZERO OFFSETS
  cmd_rud_up                = cmd_rud_up + m_zero_offset_upper_rud;
  cmd_rud_lo                = cmd_rud_lo + m_zero_offset_lower_rud;
  cmd_elv_stbd              = cmd_elv_stbd + m_zero_offset_stbd_elv;
  cmd_elv_port              = cmd_elv_port + m_zero_offset_port_elv;

  // Setting up limits
  cmd_rud_up                = vclip(cmd_rud_up,         -m_rud_limit, m_rud_limit);
  cmd_rud_lo                = vclip(cmd_rud_lo,         -m_rud_limit, m_rud_limit);
  publishing_rudder         = vclip(publishing_rudder,  -m_rud_limit, m_rud_limit);

  cmd_elv_stbd              = vclip(cmd_elv_stbd,       -m_elv_limit, m_elv_limit);
  cmd_elv_port              = vclip(cmd_elv_port,       -m_elv_limit, m_elv_limit);
  publishing_elv            = vclip(publishing_elv,     -m_elv_limit, m_elv_limit);
  
  m_thruster_percentage_main= vclip(m_thruster_percentage_main, m_thrust_min, m_thrust_max);
  m_thruster_percentage_port= vclip(thrust_port,                m_thrust_min, m_thrust_max);
  m_thruster_percentage_stbd= vclip(thrust_stbd,                m_thrust_min, m_thrust_max);


  Notify("ACTUATOR_MAP_CMD_ROLL", m_corrective_roll);
  Notify("ACTUATOR_MAP_CMD_RUDDER", publishing_rudder);
  Notify("ACTUATOR_MAP_CMD_ELEVATOR", publishing_elv);
  
  
  // Publishing the normalized angles (ranging between -1 and 1)
  m_cmd_rud_up_state        = cmd_rud_up/m_rud_limit;
  m_cmd_rud_lo_state        = cmd_rud_lo/m_rud_limit;
  m_cmd_elv_stbd_state      = cmd_elv_stbd/m_elv_limit;
  m_cmd_elv_port_state      = cmd_elv_port/m_elv_limit;

  m_cmd_rud_up_angle        = cmd_rud_up;
  m_cmd_rud_lo_angle        = cmd_rud_lo;
  m_cmd_elv_stbd_angle      = cmd_elv_stbd;
  m_cmd_elv_port_angle      = cmd_elv_port;
  
}


//------------------------------------------------------------
// Procedure: buildReport()

bool ActuatorMap_Glider::buildReport()
{
  m_msgs << "============================================" << endl;
  m_msgs << "File:                                       " << endl;
  m_msgs << "============================================" << endl;

  ACTable actab(4);
  actab << "Alpha | Bravo | Charlie | Delta";
  actab.addHeaderLines();
  actab << "one" << "two" << "three" << "four";
  m_msgs << actab.getFormattedString();

  return(true);
}
