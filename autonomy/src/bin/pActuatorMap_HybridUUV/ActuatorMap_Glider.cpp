/*****************************************************************/
/*    NAME: Supun Randeni                                        */
/*    ORGN: Dept of Mechanical Engineering, MIT, Cambridge MA    */
/*    FILE: ActuatorMap_Glider.cpp                               */
/*    DATE: 2022-10-01                                           */
/*****************************************************************/

#include "ActuatorMap_Glider.h"
#include "ACTable.h"
#include "MBUtils.h"
#include <iterator>

using namespace std;

//---------------------------------------------------------
// Constructor()

ActuatorMap_Glider::ActuatorMap_Glider() {}

//---------------------------------------------------------
// Destructor

ActuatorMap_Glider::~ActuatorMap_Glider() {}

//---------------------------------------------------------
// Procedure: OnNewMail()

bool ActuatorMap_Glider::OnNewMail(MOOSMSG_LIST& NewMail)
{
    AppCastingMOOSApp::OnNewMail(NewMail);

    MOOSMSG_LIST::iterator p;
    for (p = NewMail.begin(); p != NewMail.end(); p++)
    {
        CMOOSMsg& msg = *p;
        string key = msg.GetKey();
        double dval = msg.GetDouble();

        if (key == "CONTROL_COMMAND")
        {
            lamss::hybrid_uuv::protobuf::Frontseat raw_msg_;
            parse_for_moos(msg.GetString(), &raw_msg_);
            if (raw_msg_.has_control_cmd())
            {
                handle_control_cmd(raw_msg_.time(), raw_msg_.control_cmd());
            }
        }
        else if (key == "CORRECTED_IMU_DATA")
        {
            lamss::hybrid_uuv::protobuf::Frontseat raw_msg_;
            parse_for_moos(msg.GetString(), &raw_msg_);
            if (raw_msg_.has_euler_angles())
            {
                handle_corrected_imu_data(raw_msg_.time(), raw_msg_.euler_angles());
            }
        }
        else if (key == "GLIDER_MODE")
        {
            if (tolower(msg.GetString()) == "active")
                handle_glider_mode(true);
            else
                handle_glider_mode(false);
        }
        else if (key == "DESIRED_BUOYANCY")
        {
            // We assume this is a percentage, with 50% corresponds to neutral buoyancy
            if (!std::isnan(dval))
            {
                m_desired_buoyancy = dval;
            }
        }

        else if (key != "APPCAST_REQ") // handled by AppCastingMOOSApp
            reportRunWarning("Unhandled Mail: " + key);
    }

    return (true);
}

//---------------------------------------------------------
// Procedure: OnConnectToServer()

bool ActuatorMap_Glider::OnConnectToServer()
{
    registerVariables();
    return (true);
}

//---------------------------------------------------------
// Procedure: Iterate()
//            happens AppTick times per second

bool ActuatorMap_Glider::Iterate()
{
    AppCastingMOOSApp::Iterate();

    // First set all commands to zero
    m_cmd_rud_up_state = 0;
    m_cmd_rud_lo_state = 0;
    m_cmd_elv_stbd_state = 0;
    m_cmd_elv_port_state = 0;
    m_cmd_rud_up_angle = 0;
    m_cmd_rud_lo_angle = 0;
    m_cmd_elv_stbd_angle = 0;
    m_cmd_elv_port_angle = 0;
    m_thruster_percentage_main = 0;
    m_thruster_percentage_port = 0;
    m_thruster_percentage_stbd = 0;

    m_cmd_wgt_shft_latrl = 0;
    m_cmd_wgt_shft_axial = 0;
    m_cmd_fwd_trim_tnk = m_fwd_tt.neutral_wgt;
    m_cmd_aft_trim_tnk = m_aft_tt.neutral_wgt;
    m_cmd_fwd_port_trim_t = m_fwd_port_tt.neutral_wgt;
    m_cmd_fwd_stbd_trim_t = m_fwd_stbd_tt.neutral_wgt;
    m_cmd_aft_port_trim_t = m_aft_port_tt.neutral_wgt;
    m_cmd_aft_stbd_trim_t = m_aft_stbd_tt.neutral_wgt;
    m_cmd_bmt = m_mbt.neutral_wgt;

    // Map to actuators according to the mode
    if (m_current_mode_id == m_prop_mode_id)
    {
        // Mapping and mixing control commands to propelled mode actuators
        map_to_propelled_actuators();
    }
    else if (m_current_mode_id == m_glider_mode_id)
    {
        // Mapping and mixing control commands to gliding actuators
        map_to_gliding_actuators();
    }

    if (m_enable_buoyancy_control)
    {
        map_to_buoyancy_control_actuators();
    }

    lamss::hybrid_uuv::protobuf::Sim usimuv_act_;
    usimuv_act_.set_time(MOOSTime());
    usimuv_act_.set_platform_id(1);
    lamss::hybrid_uuv::protobuf::ACTUATOR2* actuator_;

    if (m_prop_mode_enable_diff_thrust || m_prop_mode_disable_diff_thrust_at_zero_des_spd)
    {
        // Diff thrust. No main prop
        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("port_thrust");
        actuator_->set_actuator_id(m_act_id_port_thrust);
        actuator_->set_rpm(m_thruster_percentage_port);

        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("stbd_thrust");
        actuator_->set_actuator_id(m_act_id_stbd_thrust);
        actuator_->set_rpm(m_thruster_percentage_stbd);
    }
    else
    {
        // No diff thrust. Only main prop
        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("prop");
        actuator_->set_actuator_id(m_act_id_prop);
        actuator_->set_rpm(m_thruster_percentage_main);
    }

    if (m_glide_mode_enable_rudder || m_prop_mode_enable_rudder)
    {
        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("up_rud");
        actuator_->set_actuator_id(m_act_id_top_rud);
        actuator_->set_angle(m_cmd_rud_up_angle);

        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("low_rud");
        actuator_->set_actuator_id(m_act_id_btm_rud);
        actuator_->set_angle(m_cmd_rud_lo_angle);
    }

    if (m_glide_mode_enable_elv || m_prop_mode_enable_elv)
    {
        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("port_elv");
        actuator_->set_actuator_id(m_act_id_port_elv);
        actuator_->set_angle(-m_cmd_elv_port_angle);

        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("stbd_elv");
        actuator_->set_actuator_id(m_act_id_stbd_elv);
        actuator_->set_angle(-m_cmd_elv_stbd_angle);
    }

    if (m_glide_mode_enable_cnrd || m_prop_mode_enable_cnrd)
    {
        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("port_canard");
        actuator_->set_actuator_id(m_act_id_port_cnrd);
        actuator_->set_angle(m_cmd_cnrd_port_angle);

        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("stbd_canard");
        actuator_->set_actuator_id(m_act_id_stbd_cnrd);
        actuator_->set_angle(m_cmd_cnrd_stbd_angle);
    }

    if (m_glide_mode_enable_wgt_roll)
    {
        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("wgt_shft_lateral");
        actuator_->set_actuator_id(m_act_id_moving_w_latrl);
        actuator_->set_yg(m_cmd_wgt_shft_latrl);
    }

    if (m_glide_mode_enable_wgt_shft)
    {
        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("wgt_shft_axial");
        actuator_->set_actuator_id(m_act_id_moving_w_axial);
        actuator_->set_xg(m_cmd_wgt_shft_axial);
    }

    if (m_glide_mode_enable_trim_tnk)
    {
        // Trim tanks are enabled
        if (m_tt_type == VARIABLE_WEIGHT)
        {
            if (m_tt_arrangement == FWD_AFT)
            {
                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("fwd_trim_tank");
                actuator_->set_actuator_id(m_act_id_fwd_tt);
                actuator_->set_mass(m_cmd_fwd_trim_tnk);
                actuator_->set_mass_rate(m_pump_rate_fwd_tt);

                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("aft_trim_tank");
                actuator_->set_actuator_id(m_act_id_aft_tt);
                actuator_->set_mass(m_cmd_aft_trim_tnk);
                actuator_->set_mass_rate(m_pump_rate_aft_tt);
            }
            else if (m_tt_arrangement == FWD_AFT_PORT_STBD)
            {
                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("fwd_port_trim_tank");
                actuator_->set_actuator_id(m_act_id_fwd_port_tt);
                actuator_->set_mass(m_cmd_fwd_port_trim_t);
                actuator_->set_mass_rate(m_pump_rate_fwd_port_tt);

                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("fwd_stbd_trim_tank");
                actuator_->set_actuator_id(m_act_id_fwd_stbd_tt);
                actuator_->set_mass(m_cmd_fwd_stbd_trim_t);
                actuator_->set_mass_rate(m_pump_rate_fwd_stbd_tt);

                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("aft_port_trim_tank");
                actuator_->set_actuator_id(m_act_id_aft_port_tt);
                actuator_->set_mass(m_cmd_aft_port_trim_t);
                actuator_->set_mass_rate(m_pump_rate_aft_port_tt);

                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("aft_stbd_trim_tank");
                actuator_->set_actuator_id(m_act_id_aft_stbd_tt);
                actuator_->set_mass(m_cmd_aft_stbd_trim_t);
                actuator_->set_mass_rate(m_pump_rate_aft_stbd_tt);
            }
        }
        else if (m_tt_type == VARIABLE_BUOYANCY)
        {
            if (m_tt_arrangement == FWD_AFT)
            {
                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("fwd_trim_tank");
                actuator_->set_actuator_id(m_act_id_fwd_tt);
                actuator_->set_buoyancy(m_cmd_fwd_trim_tnk);
                actuator_->set_buoyancy_rate(m_pump_rate_fwd_tt);

                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("aft_trim_tank");
                actuator_->set_actuator_id(m_act_id_aft_tt);
                actuator_->set_buoyancy(m_cmd_aft_trim_tnk);
                actuator_->set_buoyancy_rate(m_pump_rate_aft_tt);
            }
            else if (m_tt_arrangement == FWD_AFT_PORT_STBD)
            {
                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("fwd_port_trim_tank");
                actuator_->set_actuator_id(m_act_id_fwd_port_tt);
                actuator_->set_buoyancy(m_cmd_fwd_port_trim_t);
                actuator_->set_buoyancy_rate(m_pump_rate_fwd_port_tt);

                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("fwd_stbd_trim_tank");
                actuator_->set_actuator_id(m_act_id_fwd_stbd_tt);
                actuator_->set_buoyancy(m_cmd_fwd_stbd_trim_t);
                actuator_->set_buoyancy_rate(m_pump_rate_fwd_stbd_tt);

                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("aft_port_trim_tank");
                actuator_->set_actuator_id(m_act_id_aft_port_tt);
                actuator_->set_buoyancy(m_cmd_aft_port_trim_t);
                actuator_->set_buoyancy_rate(m_pump_rate_aft_port_tt);

                actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
                actuator_->set_actuator_name("aft_stbd_trim_tank");
                actuator_->set_actuator_id(m_act_id_aft_stbd_tt);
                actuator_->set_buoyancy(m_cmd_aft_stbd_trim_t);
                actuator_->set_buoyancy_rate(m_pump_rate_aft_stbd_tt);
            }
        }
    }
    else
    {
        // No trim tanks. Use main ballast tank
        actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
        actuator_->set_actuator_name("main_ballast_tank");
        actuator_->set_actuator_id(m_act_id_mbt);
        actuator_->set_mass(m_cmd_bmt);
        actuator_->set_mass_rate(m_pump_rate_mbt);
    }

    if (m_enable_buoyancy_control)
    {
        // For bottoming/grounding
        if (m_mbt_type == VARIABLE_WEIGHT)
        {
            actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
            actuator_->set_actuator_name("main_ballast_tank");
            actuator_->set_actuator_id(m_act_id_mbt);
            actuator_->set_mass(m_cmd_bmt);
            actuator_->set_mass_rate(m_pump_rate_mbt);
        }
        else if (m_mbt_type == VARIABLE_BUOYANCY)
        {
            actuator_ = usimuv_act_.mutable_act_data()->add_actuator2();
            actuator_->set_actuator_name("main_ballast_tank");
            actuator_->set_actuator_id(m_act_id_mbt);
            actuator_->set_buoyancy(m_cmd_bmt);
            actuator_->set_buoyancy_rate(m_pump_rate_mbt);
        }
    }

    std::string serialized2;
    serialize_for_moos(&serialized2, usimuv_act_);

    Notify("ACTUATOR_DATA", serialized2);

    AppCastingMOOSApp::PostReport();
    return (true);
}

//---------------------------------------------------------
// Procedure: OnStartUp()
//            happens before connection is open

bool ActuatorMap_Glider::OnStartUp()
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
        string param = tolower(biteStringX(line, '='));
        string value = line;

        bool handled = false;
        if (param == "glide_mode_enable_rudder")
        {
            handled = setBooleanOnString(m_glide_mode_enable_rudder, value);
        }
        else if (param == "glide_mode_enable_weight_roll")
        {
            handled = setBooleanOnString(m_glide_mode_enable_wgt_roll, value);
        }
        else if (param == "glide_mode_enable_weight_shift")
        {
            handled = setBooleanOnString(m_glide_mode_enable_wgt_shft, value);
        }
        else if (param == "glide_mode_enable_trim_tanks")
        {
            handled = setBooleanOnString(m_glide_mode_enable_trim_tnk, value);
        }
        else if (param == "glide_mode_enable_elevator")
        {
            handled = setBooleanOnString(m_glide_mode_enable_elv, value);
        }
        else if (param == "glide_mode_enable_canard")
        {
            handled = setBooleanOnString(m_glide_mode_enable_cnrd, value);
        }

        else if (param == "glide_mode_trim_tank_arrangement")
        {
            handled = true;
            if (tolower(value) == "fwd_aft")
            {
                m_tt_arrangement = FWD_AFT;
            }
            else if (tolower(value) == "fwd_aft_port_stbd")
            {
                m_tt_arrangement = FWD_AFT_PORT_STBD;
            }
            else
            {
                m_tt_arrangement = UNKNOWN;
                handled = false;
            }
        }
        else if (param == "glide_mode_enable_list_with_trim_tanks")
        {
            handled = setBooleanOnString(m_glide_mode_enable_tt_list, value);
        }
        else if (param == "glide_mode_trim_tank_type")
        {
            handled = true;
            if (tolower(value) == "variable_weight")
            {
                m_tt_type = VARIABLE_WEIGHT;
            }
            else if (tolower(value) == "variable_buoyancy")
            {
                m_tt_type = VARIABLE_BUOYANCY;
            }
            else
            {
                m_tt_type = VARIABLE_WEIGHT;
                handled = false;
            }
        }

        else if (param == "prop_mode_enable_elevator")
        {
            handled = setBooleanOnString(m_prop_mode_enable_elv, value);
        }
        else if (param == "prop_mode_enable_canard")
        {
            handled = setBooleanOnString(m_prop_mode_enable_cnrd, value);
        }
        else if (param == "prop_mode_enable_differential_thrust")
        {
            handled = setBooleanOnString(m_prop_mode_enable_diff_thrust, value);
        }
        else if (param == "prop_mode_disable_differential_thrust_at_zero_desired_speed")
        {
            handled = setBooleanOnString(m_prop_mode_disable_diff_thrust_at_zero_des_spd, value);
        }
        else if (param == "prop_mode_enable_rudder")
        {
            handled = setBooleanOnString(m_prop_mode_enable_rudder, value);
        }

        // Buoyancy control for bottoming/grounding related
        else if (param == "enable_buoyancy_control")
        {
            handled = setBooleanOnString(m_enable_buoyancy_control, value);
        }
        else if (param == "desired_buoyancy_max")
        {
            handled = setDoubleOnString(m_desd_buoyancy_max, value);
        }
        else if (param == "desired_buoyancy_min")
        {
            handled = setDoubleOnString(m_desd_buoyancy_min, value);
        }
        else if (param == "desired_buoyancy_neutral")
        {
            handled = setDoubleOnString(m_desd_buoyancy_neutral, value);
        }
        else if (param == "main_ballast_tank_max")
        {
            handled = setDoubleOnString(m_mbt.max_wgt, value);
        }
        else if (param == "main_ballast_tank_min")
        {
            handled = setDoubleOnString(m_mbt.min_wgt, value);
        }
        else if (param == "main_ballast_tank_neutral")
        {
            handled = setDoubleOnString(m_mbt.neutral_wgt, value);
        }
        else if (param == "main_ballast_tank_type")
        {
            handled = true;
            if (tolower(value) == "variable_weight")
            {
                m_mbt_type = VARIABLE_WEIGHT;
            }
            else if (tolower(value) == "variable_buoyancy")
            {
                m_mbt_type = VARIABLE_BUOYANCY;
            }
            else
            {
                m_mbt_type = VARIABLE_BUOYANCY;
                handled = false;
            }
        }

        else if (param == "rudder_limit")
        {
            handled = setDoubleOnString(m_rud_limit, value);
        }
        else if (param == "elevator_limit")
        {
            handled = setDoubleOnString(m_elv_limit, value);
        }
        else if (param == "canard_limit")
        {
            handled = setDoubleOnString(m_cnrd_limit, value);
        }
        else if (param == "thrust_percentage_max")
        {
            handled = setDoubleOnString(m_thrust_max, value);
        }
        else if (param == "thrust_percentage_min")
        {
            handled = setDoubleOnString(m_thrust_min, value);
        }
        else if (param == "differential_thrust_percentage_limit")
        {
            handled = setDoubleOnString(m_diff_thrust_limit, value);
        }
        else if (param == "zero_offset_upper_rudder")
        {
            handled = setDoubleOnString(m_zero_offset_upper_rud, value);
        }
        else if (param == "zero_offset_lower_rudder")
        {
            handled = setDoubleOnString(m_zero_offset_lower_rud, value);
        }
        else if (param == "zero_offset_port_elevator")
        {
            handled = setDoubleOnString(m_zero_offset_port_elv, value);
        }
        else if (param == "zero_offset_stbd_elevator")
        {
            handled = setDoubleOnString(m_zero_offset_stbd_elv, value);
        }
        else if (param == "zero_offset_port_canard")
        {
            handled = setDoubleOnString(m_zero_offset_port_cnrd, value);
        }
        else if (param == "zero_offset_stbd_canard")
        {
            handled = setDoubleOnString(m_zero_offset_stbd_cnrd, value);
        }
        else if (param == "enable_roll_compensated_fins")
        {
            handled = setBooleanOnString(m_enable_roll_comp_fins, value);
        }
        else if (param == "weight_shift_limit_lateral")
        {
            handled = setDoubleOnString(m_wgt_shft_lat_limit, value);
        }
        else if (param == "weight_shift_limit_axial")
        {
            handled = setDoubleOnString(m_wgt_shft_axl_limit, value);
        }

        else if (param == "fwd_trim_tank_max")
        {
            handled = setDoubleOnString(m_fwd_tt.max_wgt, value);
        }
        else if (param == "fwd_trim_tank_min")
        {
            handled = setDoubleOnString(m_fwd_tt.min_wgt, value);
        }
        else if (param == "fwd_trim_tank_neutral")
        {
            handled = setDoubleOnString(m_fwd_tt.neutral_wgt, value);
        }
        else if (param == "aft_trim_tank_max")
        {
            handled = setDoubleOnString(m_aft_tt.max_wgt, value);
        }
        else if (param == "aft_trim_tank_min")
        {
            handled = setDoubleOnString(m_aft_tt.min_wgt, value);
        }
        else if (param == "aft_trim_tank_neutral")
        {
            handled = setDoubleOnString(m_aft_tt.neutral_wgt, value);
        }

        else if (param == "fwd_port_trim_tank_max")
        {
            handled = setDoubleOnString(m_fwd_port_tt.max_wgt, value);
        }
        else if (param == "fwd_port_trim_tank_min")
        {
            handled = setDoubleOnString(m_fwd_port_tt.min_wgt, value);
        }
        else if (param == "fwd_port_trim_tank_neutral")
        {
            handled = setDoubleOnString(m_fwd_port_tt.neutral_wgt, value);
        }
        else if (param == "fwd_stbd_trim_tank_max")
        {
            handled = setDoubleOnString(m_fwd_stbd_tt.max_wgt, value);
        }
        else if (param == "fwd_stbd_trim_tank_min")
        {
            handled = setDoubleOnString(m_fwd_stbd_tt.min_wgt, value);
        }
        else if (param == "fwd_stbd_trim_tank_neutral")
        {
            handled = setDoubleOnString(m_fwd_stbd_tt.neutral_wgt, value);
        }
        else if (param == "aft_port_trim_tank_max")
        {
            handled = setDoubleOnString(m_aft_port_tt.max_wgt, value);
        }
        else if (param == "aft_port_trim_tank_min")
        {
            handled = setDoubleOnString(m_aft_port_tt.min_wgt, value);
        }
        else if (param == "aft_port_trim_tank_neutral")
        {
            handled = setDoubleOnString(m_aft_port_tt.neutral_wgt, value);
        }
        else if (param == "aft_stbd_trim_tank_max")
        {
            handled = setDoubleOnString(m_aft_stbd_tt.max_wgt, value);
        }
        else if (param == "aft_stbd_trim_tank_min")
        {
            handled = setDoubleOnString(m_aft_stbd_tt.min_wgt, value);
        }
        else if (param == "aft_stbd_trim_tank_neutral")
        {
            handled = setDoubleOnString(m_aft_stbd_tt.neutral_wgt, value);
        }
        else if (param == "trim_limit")
        {
            handled = setDoubleOnString(m_trim_limit, value);
        }
        else if (param == "list_limit")
        {
            handled = setDoubleOnString(m_list_limit, value);
        }

        else if (param == "glider_mode_id")
        {
            handled = setUIntOnString(m_glider_mode_id, value);
        }
        else if (param == "propelled_mode_id")
        {
            handled = setUIntOnString(m_prop_mode_id, value);
        }
        else if (param == "actuator_id_main_propeller")
        {
            handled = setUIntOnString(m_act_id_prop, value);
        }
        else if (param == "actuator_id_top_rudder")
        {
            handled = setUIntOnString(m_act_id_top_rud, value);
        }
        else if (param == "actuator_id_bottom_rudder")
        {
            handled = setUIntOnString(m_act_id_btm_rud, value);
        }
        else if (param == "actuator_id_port_elevator")
        {
            handled = setUIntOnString(m_act_id_port_elv, value);
        }
        else if (param == "actuator_id_stbd_elevator")
        {
            handled = setUIntOnString(m_act_id_stbd_elv, value);
        }
        else if (param == "actuator_id_axial_moving_weight")
        {
            handled = setUIntOnString(m_act_id_moving_w_axial, value);
        }
        else if (param == "actuator_id_lateral_moving_weight")
        {
            handled = setUIntOnString(m_act_id_moving_w_latrl, value);
        }
        else if (param == "actuator_id_fwd_trimtank")
        {
            handled = setUIntOnString(m_act_id_fwd_tt, value);
        }
        else if (param == "actuator_id_aft_trimtank")
        {
            handled = setUIntOnString(m_act_id_aft_tt, value);
        }
        else if (param == "actuator_id_main_ballast_tank")
        {
            handled = setUIntOnString(m_act_id_mbt, value);
        }
        else if (param == "actuator_id_port_thruster")
        {
            handled = setUIntOnString(m_act_id_port_thrust, value);
        }
        else if (param == "actuator_id_stbd_thruster")
        {
            handled = setUIntOnString(m_act_id_stbd_thrust, value);
        }
        else if (param == "actuator_id_fwd_port_trimtank")
        {
            handled = setUIntOnString(m_act_id_fwd_port_tt, value);
        }
        else if (param == "actuator_id_fwd_stbd_trimtank")
        {
            handled = setUIntOnString(m_act_id_fwd_stbd_tt, value);
        }
        else if (param == "actuator_id_aft_port_trimtank")
        {
            handled = setUIntOnString(m_act_id_aft_port_tt, value);
        }
        else if (param == "actuator_id_aft_stbd_trimtank")
        {
            handled = setUIntOnString(m_act_id_aft_stbd_tt, value);
        }
        else if (param == "actuator_id_port_canard")
        {
            handled = setUIntOnString(m_act_id_port_cnrd, value);
        }
        else if (param == "actuator_id_stbd_canard")
        {
            handled = setUIntOnString(m_act_id_stbd_cnrd, value);
        }

        else if (param == "pump_rate_fwd_trim_tank")
        {
            handled = setDoubleOnString(m_pump_rate_fwd_tt, value);
        }
        else if (param == "pump_rate_aft_trim_tank")
        {
            handled = setDoubleOnString(m_pump_rate_aft_tt, value);
        }
        else if (param == "pump_rate_fwd_port_trim_tank")
        {
            handled = setDoubleOnString(m_pump_rate_fwd_port_tt, value);
        }
        else if (param == "pump_rate_fwd_stbd_trim_tank")
        {
            handled = setDoubleOnString(m_pump_rate_fwd_stbd_tt, value);
        }
        else if (param == "pump_rate_aft_port_trim_tank")
        {
            handled = setDoubleOnString(m_pump_rate_aft_port_tt, value);
        }
        else if (param == "pump_rate_aft_stbd_trim_tank")
        {
            handled = setDoubleOnString(m_pump_rate_aft_stbd_tt, value);
        }
        else if (param == "pump_rate_main_ballast_tank")
        {
            handled = setDoubleOnString(m_pump_rate_mbt, value);
        }

        if (!handled)
            reportUnhandledConfigWarning(orig);
    }

    registerVariables();
    return (true);
}

//---------------------------------------------------------
// Procedure: registerVariables()

void ActuatorMap_Glider::registerVariables()
{
    AppCastingMOOSApp::RegisterVariables();
    Register("CONTROL_COMMAND", 0);
    Register("CORRECTED_IMU_DATA", 0);
    Register("GLIDER_MODE", 0);
    Register("DESIRED_BUOYANCY", 0);
}

//---------------------------------------------------------
// Handle CONTROL_COMMAND data
void ActuatorMap_Glider::handle_control_cmd(
    double rcvd_time, const lamss::hybrid_uuv::protobuf::ControlCommand& cntl_cmd)
{
    if (cntl_cmd.has_corrective_roll())
    {
        if (!std::isnan(cntl_cmd.corrective_roll()))
            m_corrective_roll = cntl_cmd.corrective_roll();
    }
    if (cntl_cmd.has_corrective_pitch())
    {
        if (!std::isnan(cntl_cmd.corrective_pitch()))
            m_corrective_pitch = cntl_cmd.corrective_pitch(); // Positive corrective pitches nose up
    }
    if (cntl_cmd.has_corrective_depth())
    {
        if (!std::isnan(cntl_cmd.corrective_depth()))
            m_corrective_depth = cntl_cmd.corrective_depth();
    }
    if (cntl_cmd.has_corrective_heading())
    {
        if (!std::isnan(cntl_cmd.corrective_heading()))
            m_corrective_heading = cntl_cmd.corrective_heading();
    }
    if (cntl_cmd.has_corrective_speed())
    {
        if (!std::isnan(cntl_cmd.corrective_speed()))
            m_corrective_speed = cntl_cmd.corrective_speed();
    }
    if (cntl_cmd.desired_course().has_desired_pitch())
    {
        if (!std::isnan(cntl_cmd.desired_course().desired_pitch()))
            m_desired_glide_angle = cntl_cmd.desired_course().desired_pitch();
    }
    if (cntl_cmd.desired_course().has_desired_speed())
    {
        if (cntl_cmd.desired_course().desired_speed() == 0 &&
            m_prop_mode_disable_diff_thrust_at_zero_des_spd)
        {
            m_prop_mode_enable_diff_thrust = false;
        }
        if (abs(cntl_cmd.desired_course().desired_speed()) > 0 &&
            m_prop_mode_disable_diff_thrust_at_zero_des_spd)
        {
            m_prop_mode_enable_diff_thrust = true;
        }
    }
}

//---------------------------------------------------------
// Handle CORRECTED_IMU_DATA data
void ActuatorMap_Glider::handle_corrected_imu_data(
    double rcvd_time, const lamss::hybrid_uuv::protobuf::EulerAngles& corr_imu_)
{
    if (corr_imu_.has_roll())
    {
        if (!std::isnan(corr_imu_.roll()))
            m_current_pose.roll = corr_imu_.roll();
    }
    if (corr_imu_.has_pitch())
    {
        if (!std::isnan(corr_imu_.pitch()))
            m_current_pose.pitch = corr_imu_.pitch();
    }
    if (corr_imu_.has_heading())
    {
        if (!std::isnan(corr_imu_.heading()))
            m_current_pose.heading = corr_imu_.heading();
    }
}

//---------------------------------------------------------
// Handle glider mode active/inactive
void ActuatorMap_Glider::handle_glider_mode(bool glider_mode_active)
{
    if (glider_mode_active)
    {
        m_current_mode_id = m_glider_mode_id;

        // Publish VEHICLE_MODE for pControlEngine_Vlamss
        lamss::hybrid_uuv::protobuf::Frontseat veh_mode_;
        veh_mode_.set_time(MOOSTime());
        veh_mode_.mutable_vehicle_mode()->set_mode_id(m_glider_mode_id);
        veh_mode_.mutable_vehicle_mode()->set_mode_name("gliding");
        veh_mode_.mutable_vehicle_mode()->set_use_pitch_commands(true);
        std::string serialized;
        serialize_for_moos(&serialized, veh_mode_);
        Notify("VEHICLE_MODE", serialized);
    }
    else
    {
        m_current_mode_id = m_prop_mode_id;

        // Publish VEHICLE_MODE for pControlEngine_Vlamss
        lamss::hybrid_uuv::protobuf::Frontseat veh_mode_;
        veh_mode_.set_time(MOOSTime());
        veh_mode_.mutable_vehicle_mode()->set_mode_id(m_prop_mode_id);
        veh_mode_.mutable_vehicle_mode()->set_mode_name("propelled");
        veh_mode_.mutable_vehicle_mode()->set_use_pitch_commands(false);
        std::string serialized;
        serialize_for_moos(&serialized, veh_mode_);
        Notify("VEHICLE_MODE", serialized);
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

    bool enable_tt_list = m_glide_mode_enable_tt_list && m_tt_arrangement == FWD_AFT_PORT_STBD;
    double port_tt_diff = 0;
    double stbd_tt_diff = 0;

    if (m_glide_mode_enable_rudder && !m_glide_mode_enable_wgt_roll && !enable_tt_list)
    {
        // Rudder only
        m_cmd_rud_up_angle = m_corrective_heading; // +ve rudder will increase hdg
        m_cmd_rud_lo_angle = m_corrective_heading; // +ve rudder will increase hdg
    }

    if (!m_glide_mode_enable_rudder && m_glide_mode_enable_wgt_roll && !enable_tt_list)
    {
        // Roll-to-turn (using weight roll) only
        m_cmd_wgt_shft_latrl = m_corrective_heading; // +ve axial shift will roll to stbd
    }

    if (!m_glide_mode_enable_rudder && !m_glide_mode_enable_wgt_roll && enable_tt_list)
    {
        // Roll-to-turn using trim tank listing only
        port_tt_diff = -m_corrective_heading; // +ve will increase the water vol
        stbd_tt_diff = m_corrective_heading;  // +ve will increase the water vol
    }

    if (m_glide_mode_enable_rudder && m_glide_mode_enable_wgt_roll && !enable_tt_list)
    {
        // Both rudder and roll-to-turn (r2t) using weight roll are enabled
        double rud_ratio = m_rud_limit / (m_rud_limit + m_wgt_shft_lat_limit);
        double r2t_ratio = m_wgt_shft_lat_limit / (m_rud_limit + m_wgt_shft_lat_limit);

        m_cmd_rud_up_angle = m_corrective_heading * rud_ratio; // +ve rudder will increase hdg
        m_cmd_rud_lo_angle = m_corrective_heading * rud_ratio; // +ve rudder will increase hdg
        m_cmd_wgt_shft_latrl =
            m_corrective_heading * r2t_ratio; // +ve axial shift will roll to stbd
    }

    if (m_glide_mode_enable_rudder && !m_glide_mode_enable_wgt_roll && enable_tt_list)
    {
        // Both rudder and roll-to-turn using trim tank listing are enabled
        double fwd_port_tt_range = m_fwd_port_tt.max_wgt - m_fwd_port_tt.min_wgt;
        double fwd_stbd_tt_range = m_fwd_stbd_tt.max_wgt - m_fwd_stbd_tt.min_wgt;
        double aft_port_tt_range = m_aft_port_tt.max_wgt - m_aft_port_tt.min_wgt;
        double aft_stbd_tt_range = m_aft_stbd_tt.max_wgt - m_aft_stbd_tt.min_wgt;

        double port_tt_range =
            (fwd_port_tt_range < aft_port_tt_range) ? fwd_port_tt_range : aft_port_tt_range;
        double stbd_tt_range =
            (fwd_stbd_tt_range < aft_stbd_tt_range) ? fwd_stbd_tt_range : aft_stbd_tt_range;

        double rud_ratio = m_rud_limit / (m_rud_limit + port_tt_range * 2 + stbd_tt_range * 2);
        double port_tt_ratio =
            port_tt_range / (m_rud_limit + port_tt_range * 2 + stbd_tt_range * 2);
        double stbd_tt_ratio =
            stbd_tt_range / (m_rud_limit + port_tt_range * 2 + stbd_tt_range * 2);

        m_cmd_rud_up_angle = m_corrective_heading * rud_ratio; // +ve rudder will increase hdg
        m_cmd_rud_lo_angle = m_corrective_heading * rud_ratio; // +ve rudder will increase hdg
        port_tt_diff = -m_corrective_heading * port_tt_ratio;  // +ve will increase the water vol
        stbd_tt_diff = m_corrective_heading * stbd_tt_ratio;   // +ve will increase the water vol
    }

    // -------------------------------------------------------------
    // SPEED CORRECTIVE MIXING
    double tt_weight_diff = 0;
    if (m_desired_glide_angle > 0)
    { // Assuming +ve glide angle pitched the nose up
        // vehicle is supposed to glide up, empty the tanks to reduce the weight
        tt_weight_diff = -m_corrective_speed;
    }
    else
    {
        // vehicle is supposed to glide down, fill the tanks to increase weight
        tt_weight_diff = m_corrective_speed;
    }

    // -------------------------------------------------------------
    // PITCH CORRECTIVE MIXING (GLIDE ANGLE)
    double fwd_tt_diff = 0;
    double aft_tt_diff = 0;
    if (m_glide_mode_enable_wgt_shft && !m_glide_mode_enable_trim_tnk && !m_glide_mode_enable_cnrd)
    {
        // weight shift only
        m_cmd_wgt_shft_axial = m_corrective_pitch; // +ve moves weight further aft, pitching nose up
    }

    if (!m_glide_mode_enable_wgt_shft && m_glide_mode_enable_trim_tnk && !m_glide_mode_enable_cnrd)
    {
        // trim tanks only
        fwd_tt_diff = -m_corrective_pitch; // +ve will increase the water volume
        aft_tt_diff = m_corrective_pitch;  // +ve will increase the water volume
    }

    double canard_ = 0;
    if (!m_glide_mode_enable_wgt_shft && !m_glide_mode_enable_trim_tnk && m_glide_mode_enable_cnrd)
    {
        // Canards only
        canard_ = m_corrective_pitch;
    }

    if (m_glide_mode_enable_wgt_shft && m_glide_mode_enable_trim_tnk && !m_glide_mode_enable_cnrd)
    {
        // Both weight shift and trim tanks
        double wgt_shft_range = m_wgt_shft_axl_limit * 2;
        double fwd_tt_range = m_fwd_tt.max_wgt - m_fwd_tt.min_wgt;
        double aft_tt_range = m_aft_tt.max_wgt - m_aft_tt.min_wgt;
        double wgt_shft_ratio = wgt_shft_range / (wgt_shft_range + fwd_tt_range + aft_tt_range);
        double fwd_tt_ratio = fwd_tt_range / (wgt_shft_range + fwd_tt_range + aft_tt_range);
        double aft_tt_ratio = aft_tt_range / (wgt_shft_range + fwd_tt_range + aft_tt_range);

        m_cmd_wgt_shft_axial = m_corrective_pitch * wgt_shft_ratio; // +ve moves weight further aft,
                                                                    //  pitching nose up
        fwd_tt_diff = -m_corrective_pitch * fwd_tt_ratio; // +ve will increase the water vol
        aft_tt_diff = m_corrective_pitch * aft_tt_ratio;  // +ve will increase the water vol
    }

    if (!m_glide_mode_enable_wgt_shft && m_glide_mode_enable_trim_tnk && m_glide_mode_enable_cnrd)
    {
        // Both trim tanks and canards
        double fwd_tt_range = m_fwd_tt.max_wgt - m_fwd_tt.min_wgt;
        double aft_tt_range = m_aft_tt.max_wgt - m_aft_tt.min_wgt;
        double conard_ratio = m_cnrd_limit / (m_cnrd_limit + fwd_tt_range + aft_tt_range);
        double fwd_tt_ratio = fwd_tt_range / (m_cnrd_limit + fwd_tt_range + aft_tt_range);
        double aft_tt_ratio = aft_tt_range / (m_cnrd_limit + fwd_tt_range + aft_tt_range);

        fwd_tt_diff = -m_corrective_pitch * fwd_tt_ratio; // +ve will increase the water vol
        aft_tt_diff = m_corrective_pitch * aft_tt_ratio;  // +ve will increase the water vol
        canard_ = m_corrective_pitch * conard_ratio;
    }

    // -------------------------------------------------------------
    // TRIM TANK TYPE - VARIABLE WEIGHT/BUOYANCY
    if (m_tt_type == VARIABLE_BUOYANCY)
    {
        tt_weight_diff = -tt_weight_diff;

        fwd_tt_diff = -fwd_tt_diff;
        aft_tt_diff = -aft_tt_diff;

        port_tt_diff = -port_tt_diff;
        stbd_tt_diff = -stbd_tt_diff;
    }

    // -------------------------------------------------------------
    // MIXING SPEED AND GLIDE ANGLE (PITCH)
    if (m_glide_mode_enable_trim_tnk)
    {
        // If trim tanks are enabled

        // Apply trim diff limit
        fwd_tt_diff = vclip(fwd_tt_diff, -m_trim_limit, m_trim_limit);
        aft_tt_diff = vclip(aft_tt_diff, -m_trim_limit, m_trim_limit);

        if (m_tt_arrangement == FWD_AFT)
        {
            // Only two trim tanks - forward and aft
            m_cmd_fwd_trim_tnk = m_fwd_tt.neutral_wgt + tt_weight_diff + fwd_tt_diff;
            m_cmd_aft_trim_tnk = m_aft_tt.neutral_wgt + tt_weight_diff + aft_tt_diff;
        }
        else if (m_tt_arrangement == FWD_AFT_PORT_STBD)
        {
            // Four trim tanks

            // Apply list diff limit
            port_tt_diff = vclip(port_tt_diff, -m_list_limit, m_list_limit);
            stbd_tt_diff = vclip(stbd_tt_diff, -m_list_limit, m_list_limit);

            m_cmd_fwd_port_trim_t =
                m_fwd_port_tt.neutral_wgt + tt_weight_diff + fwd_tt_diff + port_tt_diff;
            m_cmd_fwd_stbd_trim_t =
                m_fwd_stbd_tt.neutral_wgt + tt_weight_diff + fwd_tt_diff + stbd_tt_diff;
            m_cmd_aft_port_trim_t =
                m_aft_port_tt.neutral_wgt + tt_weight_diff + aft_tt_diff + port_tt_diff;
            m_cmd_aft_stbd_trim_t =
                m_aft_stbd_tt.neutral_wgt + tt_weight_diff + aft_tt_diff + stbd_tt_diff;
        }
    }
    else
    {
        // Otherwise, only main ballast tanks (main buoyancy engine) is enabled
        m_cmd_bmt = m_mbt.neutral_wgt + tt_weight_diff;
    }

    // Setting up zero offsets
    m_cmd_cnrd_port_angle = canard_ + m_zero_offset_port_cnrd;
    m_cmd_cnrd_stbd_angle = canard_ + m_zero_offset_stbd_cnrd;

    // -------------------------------------------------------------
    // APPLYING ACTUATOR LIMITS

    // For heading control
    m_cmd_rud_up_angle = vclip(m_cmd_rud_up_angle, -m_rud_limit, m_rud_limit);
    m_cmd_rud_lo_angle = vclip(m_cmd_rud_lo_angle, -m_rud_limit, m_rud_limit);
    m_cmd_rud_up_state = m_cmd_rud_up_angle / m_rud_limit;
    m_cmd_rud_lo_state = m_cmd_rud_lo_angle / m_rud_limit;
    m_cmd_cnrd_port_angle = vclip(m_cmd_cnrd_port_angle, -m_cnrd_limit, m_cnrd_limit);
    m_cmd_cnrd_stbd_angle = vclip(m_cmd_cnrd_stbd_angle, -m_cnrd_limit, m_cnrd_limit);
    m_cmd_cnrd_port_state = m_cmd_cnrd_port_angle / m_cnrd_limit;
    m_cmd_cnrd_stbd_state = m_cmd_cnrd_stbd_angle / m_cnrd_limit;

    m_cmd_wgt_shft_latrl = vclip(m_cmd_wgt_shft_latrl, -m_wgt_shft_lat_limit, m_wgt_shft_lat_limit);

    // For speed and glide angle control
    m_cmd_wgt_shft_axial = vclip(m_cmd_wgt_shft_axial, -m_wgt_shft_axl_limit, m_wgt_shft_axl_limit);
    m_cmd_fwd_trim_tnk = vclip(m_cmd_fwd_trim_tnk, m_fwd_tt.min_wgt, m_fwd_tt.max_wgt);
    m_cmd_aft_trim_tnk = vclip(m_cmd_aft_trim_tnk, m_aft_tt.min_wgt, m_aft_tt.max_wgt);
    m_cmd_fwd_port_trim_t =
        vclip(m_cmd_fwd_port_trim_t, m_fwd_port_tt.min_wgt, m_fwd_port_tt.max_wgt);
    m_cmd_fwd_stbd_trim_t =
        vclip(m_cmd_fwd_stbd_trim_t, m_fwd_stbd_tt.min_wgt, m_fwd_stbd_tt.max_wgt);
    m_cmd_aft_port_trim_t =
        vclip(m_cmd_aft_port_trim_t, m_aft_port_tt.min_wgt, m_aft_port_tt.max_wgt);
    m_cmd_aft_stbd_trim_t =
        vclip(m_cmd_aft_stbd_trim_t, m_aft_stbd_tt.min_wgt, m_aft_stbd_tt.max_wgt);
    m_cmd_bmt = vclip(m_cmd_bmt, m_mbt.min_wgt, m_mbt.max_wgt);
}

//---------------------------------------------------------
// Map and mix control commands to propelled mode actuators
void ActuatorMap_Glider::map_to_propelled_actuators()
{
    // -------------------------------------------------------------
    // SPEED MIXING
    double thrust_speed = 0;
    if (m_prop_mode_enable_diff_thrust)
    {
        thrust_speed = m_corrective_speed;
    }
    else
    {
        // Single main prop
        m_thruster_percentage_main = m_corrective_speed;
    }

    // -------------------------------------------------------------
    // DIFF PROP & RUDDER MIXING
    double rudder_ = 0;
    double thrust_port = 0;
    double thrust_stbd = 0;
    if (m_prop_mode_enable_rudder && !m_prop_mode_enable_diff_thrust)
    {
        // Rudder Only
        rudder_ = m_corrective_heading;
    }
    if (!m_prop_mode_enable_rudder && m_prop_mode_enable_diff_thrust)
    {
        // Diff thrust only
        rudder_ = 0;
        thrust_port =
            thrust_speed + vclip(m_corrective_heading, -m_diff_thrust_limit, m_diff_thrust_limit);
        thrust_stbd =
            thrust_speed + vclip(-m_corrective_heading, -m_diff_thrust_limit, m_diff_thrust_limit);
    }
    if (m_prop_mode_enable_rudder && m_prop_mode_enable_diff_thrust)
    {
        // Both rudder and diff thrust
        double rud_ratio = m_rud_limit / (m_rud_limit + m_diff_thrust_limit * 2);
        double diff_ratio = m_diff_thrust_limit * 2 / (m_rud_limit + m_diff_thrust_limit * 2);

        rudder_ = m_corrective_heading * rud_ratio;
        thrust_port = thrust_speed + diff_ratio * vclip(m_corrective_heading, -m_diff_thrust_limit,
                                                        m_diff_thrust_limit);
        thrust_stbd = thrust_speed + diff_ratio * vclip(-m_corrective_heading, -m_diff_thrust_limit,
                                                        m_diff_thrust_limit);
    }

    // -------------------------------------------------------------
    // ELEVATOR AND CANARD MIXING
    // Note: we assume that canards are located fwd of hydrodynamic center of pressure
    double elvator_ = 0;
    double canard_ = 0;
    if (m_prop_mode_enable_elv && !m_prop_mode_enable_cnrd)
    {
        // Elevators Only
        elvator_ = m_corrective_pitch;
    }
    else if (!m_prop_mode_enable_elv && m_prop_mode_enable_cnrd)
    {
        // canards Only
        canard_ =
            m_corrective_pitch; // Doesn't need to provide opposite values, uSimUnderseaVehicle
        //                                 handles it from the configured xg of the canard
    }
    else if (m_prop_mode_enable_elv && m_prop_mode_enable_cnrd)
    {
        double cnrd_ratio = m_cnrd_limit / (m_cnrd_limit + m_elv_limit);
        double elv_ratio = m_elv_limit / (m_cnrd_limit + m_elv_limit);

        elvator_ = m_corrective_pitch * elv_ratio;
        canard_ = m_corrective_pitch * cnrd_ratio;
    }

    // -------------------------------------------------------------
    // CONTROL MIXING
    double publishing_rudder = 0;
    double publishing_elv = 0;

    double cmd_rud_up = 0;
    double cmd_rud_lo = 0;
    double cmd_elv_port = 0;
    double cmd_elv_stbd = 0;

    if (m_enable_roll_comp_fins)
    {
        // Control mixing with roll compensation + roll correction
        cmd_rud_up = rudder_ * cos(m_current_pose.roll * M_PI / 180) -
                     elvator_ * sin(m_current_pose.roll * M_PI / 180) + m_corrective_roll;

        cmd_rud_lo = rudder_ * cos(m_current_pose.roll * M_PI / 180) -
                     elvator_ * sin(m_current_pose.roll * M_PI / 180) - m_corrective_roll;

        cmd_elv_port = rudder_ * sin(m_current_pose.roll * M_PI / 180) +
                       elvator_ * cos(m_current_pose.roll * M_PI / 180) - m_corrective_roll;

        cmd_elv_stbd = rudder_ * sin(m_current_pose.roll * M_PI / 180) +
                       elvator_ * cos(m_current_pose.roll * M_PI / 180) + m_corrective_roll;

        // Only roll compensation
        publishing_rudder = rudder_ * cos(m_current_pose.roll * M_PI / 180) -
                            elvator_ * sin(m_current_pose.roll * M_PI / 180);
        publishing_elv = rudder_ * sin(m_current_pose.roll * M_PI / 180) +
                         elvator_ * cos(m_current_pose.roll * M_PI / 180);
    }
    else
    {
        // Without roll compensation, only roll correction
        // Heading and roll control mixing
        cmd_rud_up = rudder_ + m_corrective_roll;
        cmd_rud_lo = rudder_ - m_corrective_roll;
        publishing_rudder = rudder_;
        // depth and pitch control with roll mixing
        cmd_elv_stbd = elvator_ + m_corrective_roll;
        cmd_elv_port = elvator_ - m_corrective_roll;
        publishing_elv = elvator_;
    }
    // ----------------------------

    // SETTING UP ZERO OFFSETS
    cmd_rud_up = cmd_rud_up + m_zero_offset_upper_rud;
    cmd_rud_lo = cmd_rud_lo + m_zero_offset_lower_rud;
    cmd_elv_stbd = cmd_elv_stbd + m_zero_offset_stbd_elv;
    cmd_elv_port = cmd_elv_port + m_zero_offset_port_elv;
    double cmd_cnrd_port = canard_ + m_zero_offset_port_cnrd;
    double cmd_cnrd_stbd = canard_ + m_zero_offset_stbd_cnrd;

    // Setting up limits
    cmd_rud_up = vclip(cmd_rud_up, -m_rud_limit, m_rud_limit);
    cmd_rud_lo = vclip(cmd_rud_lo, -m_rud_limit, m_rud_limit);
    publishing_rudder = vclip(publishing_rudder, -m_rud_limit, m_rud_limit);

    cmd_elv_stbd = vclip(cmd_elv_stbd, -m_elv_limit, m_elv_limit);
    cmd_elv_port = vclip(cmd_elv_port, -m_elv_limit, m_elv_limit);
    publishing_elv = vclip(publishing_elv, -m_elv_limit, m_elv_limit);

    m_thruster_percentage_main = vclip(m_thruster_percentage_main, m_thrust_min, m_thrust_max);
    m_thruster_percentage_port = vclip(thrust_port, m_thrust_min, m_thrust_max);
    m_thruster_percentage_stbd = vclip(thrust_stbd, m_thrust_min, m_thrust_max);

    cmd_cnrd_port = vclip(cmd_cnrd_port, -m_cnrd_limit, m_cnrd_limit);
    cmd_cnrd_stbd = vclip(cmd_cnrd_stbd, -m_cnrd_limit, m_cnrd_limit);

    Notify("ACTUATOR_MAP_CMD_ROLL", m_corrective_roll);
    Notify("ACTUATOR_MAP_CMD_RUDDER", publishing_rudder);
    Notify("ACTUATOR_MAP_CMD_ELEVATOR", publishing_elv);
    Notify("ACTUATOR_MAP_CMD_CANARD", canard_);

    // Publishing the normalized angles (ranging between -1 and 1)
    m_cmd_rud_up_state = cmd_rud_up / m_rud_limit;
    m_cmd_rud_lo_state = cmd_rud_lo / m_rud_limit;
    m_cmd_elv_stbd_state = cmd_elv_stbd / m_elv_limit;
    m_cmd_elv_port_state = cmd_elv_port / m_elv_limit;
    m_cmd_cnrd_port_state = cmd_cnrd_port / m_cnrd_limit;
    m_cmd_cnrd_stbd_state = cmd_cnrd_stbd / m_cnrd_limit;

    m_cmd_rud_up_angle = cmd_rud_up;
    m_cmd_rud_lo_angle = cmd_rud_lo;
    m_cmd_elv_stbd_angle = cmd_elv_stbd;
    m_cmd_elv_port_angle = cmd_elv_port;
    m_cmd_cnrd_port_angle = cmd_cnrd_port;
    m_cmd_cnrd_stbd_angle = cmd_cnrd_stbd;
}

//---------------------------------------------------------
// Map desired buoyancy commands to the actuators
void ActuatorMap_Glider::map_to_buoyancy_control_actuators()
{
    double desd_buoy_pos_range = m_desd_buoyancy_max - m_desd_buoyancy_neutral;
    double desd_buoy_neg_range = m_desd_buoyancy_neutral - m_desd_buoyancy_min;
    double mbt_pos_range = m_mbt.max_wgt - m_mbt.neutral_wgt;
    double mbt_neg_range = m_mbt.neutral_wgt - m_mbt.min_wgt;

    double bmt_diff = 0;
    double desd_buoyancy_diff = m_desired_buoyancy - m_desd_buoyancy_neutral;
    if (m_desired_buoyancy > m_desd_buoyancy_neutral)
    {
        // Positive buoyancy
        bmt_diff = desd_buoyancy_diff * mbt_pos_range / desd_buoy_pos_range;
    }
    else
    {
        // Negative buoyancy
        bmt_diff = desd_buoyancy_diff * mbt_neg_range / desd_buoy_neg_range;
    }

    if (m_mbt_type == VARIABLE_WEIGHT)
    {
        // If higher values of m_cmd_bmt means higher weight
        bmt_diff = -bmt_diff;
    }

    m_cmd_bmt = m_mbt.neutral_wgt + bmt_diff;
    m_cmd_bmt =
        vclip(m_cmd_bmt, m_mbt.min_wgt, m_mbt.max_wgt); // This is not really necessary, but..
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

    return (true);
}
