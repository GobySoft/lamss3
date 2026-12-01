/*****************************************************************/
/*    NAME: Supun Randeni                                        */
/*    ORGN: Dept of Mechanical Engineering, MIT, Cambridge MA    */
/*    FILE: ControlEngine.cpp                                   */
/*    DATE: 2022-01-18                                           */
/*                                                               */
/*****************************************************************/

#include "ControlEngine.h"
#include "ACTable.h"
#include "MBUtils.h"
#include <iterator>

using namespace std;

//---------------------------------------------------------
// Constructor()

ControlEngine::ControlEngine()
{
    m_pose_current.depth = 15000; // To avoid unintended diving if the depth sensor malfunctioned
    m_use_pitch_cmds = false;
    m_use_roll_cmds = false;
}

//---------------------------------------------------------
// Destructor

ControlEngine::~ControlEngine() {}

//---------------------------------------------------------
// Procedure: OnNewMail()

bool ControlEngine::OnNewMail(MOOSMSG_LIST& NewMail)
{
    AppCastingMOOSApp::OnNewMail(NewMail);

    MOOSMSG_LIST::iterator p;
    for (p = NewMail.begin(); p != NewMail.end(); p++)
    {
        CMOOSMsg& msg = *p;
        string key = msg.GetKey();
        double dval = msg.GetDouble();

        if (key == "RAW_IMU_DATA")
        {
            lamss::hybrid_uuv::protobuf::Frontseat raw_msg_;
            parse_for_moos(msg.GetString(), &raw_msg_);
            if (raw_msg_.has_euler_angles())
            {
                handle_raw_imu(raw_msg_.time(), raw_msg_.euler_angles());
            }
        }
        else if (key == "RAW_DEPTH_DATA")
        {
            lamss::hybrid_uuv::protobuf::Frontseat raw_msg_;
            parse_for_moos(msg.GetString(), &raw_msg_);
            if (raw_msg_.has_adc_data())
            {
                handle_raw_depth(raw_msg_.time(), raw_msg_.adc_data());
            }
        }
        else if (key == "NAV_SPEED")
        {
            m_pose_current.speed = dval;
        }
        else if (key == "DESIRED_COURSE")
        {
            lamss::hybrid_uuv::protobuf::Frontseat raw_msg_;
            parse_for_moos(msg.GetString(), &raw_msg_);
            if (raw_msg_.has_desired_course())
            {
                handle_desired_course(raw_msg_.time(), raw_msg_.desired_course());
            }
        }
        else if (key == "UPDATE_PID_GAINS")
        {
            lamss::hybrid_uuv::protobuf::Frontseat raw_msg_;
            parse_for_moos(msg.GetString(), &raw_msg_);
            if (raw_msg_.has_update_pid())
            {
                handle_update_pid_gains(raw_msg_.time(), raw_msg_.update_pid());
            }
        }
        else if (key == "VEHICLE_MODE")
        {
            lamss::hybrid_uuv::protobuf::Frontseat raw_msg_;
            parse_for_moos(msg.GetString(), &raw_msg_);
            if (raw_msg_.has_vehicle_mode())
            {
                handle_vehicle_mode(raw_msg_.time(), raw_msg_.vehicle_mode());
            }
        }

        else if (key == "KILL_ACTUATORS")
        {
            m_kill_actuators = true;
        }
        else if (key == "NAV_DEPTH")
        {
            m_pose_current.depth = dval;
        }

        // Runtime IMU offset corrections
        else if (key == "CORRECT_IMU_OFFSET_ROLL")
        {
            m_pose_offset.roll = m_pose_current.roll;
            write_imu_offset(m_pose_current.roll, m_pose_current.pitch, m_pose_current.hdg);
        }
        else if (key == "CORRECT_IMU_OFFSET_PITCH")
        {
            m_pose_offset.pitch = m_pose_current.pitch;
            write_imu_offset(m_pose_current.roll, m_pose_current.pitch, m_pose_current.hdg);
        }
        else if (key == "CORRECT_IMU_OFFSET_HEADING")
        {
            m_pose_offset.hdg = m_pose_current.hdg;
            write_imu_offset(m_pose_current.roll, m_pose_current.pitch, m_pose_current.hdg);
        }

        // Also ingesting DESIRED_*
        else if (key == "DESIRED_HEADING")
        {
            m_pose_desired.hdg = dval;
            // resetting error integral
            if (abs(m_pose_desired.hdg - m_pose_desired_prev.hdg) > 0)
                m_error_hdg.error_integral = 0.0;
            m_pose_desired_prev.hdg = m_pose_desired.hdg;
        }
        else if (key == "DESIRED_SPEED")
        {
            m_pose_desired.speed = dval;
            // resetting error integral
            if (abs(m_pose_desired.speed - m_pose_desired_prev.speed) > 0)
                m_error_speed.error_integral = 0.0;
            m_pose_desired_prev.speed = m_pose_desired.speed;
        }
        else if (key == "DESIRED_DEPTH")
        {
            m_pose_desired.depth = dval;
            // resetting error integral
            if (abs(m_pose_desired.depth - m_pose_desired_prev.depth) > 0)
                m_error_depth.error_integral = 0.0;
            m_pose_desired_prev.depth = m_pose_desired.depth;
        }
        else if (key == "DESIRED_GLIDESLOPE")
        {
            if (m_use_pitch_cmds)
            {
                m_pose_desired.pitch = dval;
                if (!m_desired_pitch_postv_nose_up)
                {
                    m_pose_desired.pitch = -dval;
                }
                // resetting error integral
                if (abs(m_pose_desired.pitch - m_pose_desired_prev.pitch) > 0)
                    m_error_pitch.error_integral = 0.0;
                m_pose_desired_prev.pitch = m_pose_desired.pitch;
            }
        }
        else if (key == "DESIRED_ROLL")
        {
            if (m_use_roll_cmds)
            {
                m_pose_desired.roll = dval;
                if (!m_desired_roll_postv_to_stbd)
                {
                    m_pose_desired.roll = -dval;
                }

                // resetting error integral
                if (abs(m_pose_desired.roll - m_pose_desired_prev.roll) > 0)
                    m_error_roll.error_integral = 0.0;
                m_pose_desired_prev.roll = m_pose_desired.roll;
            }
        }

        else if (key != "APPCAST_REQ") // handled by AppCastingMOOSApp
            reportRunWarning("Unhandled Mail: " + key);
    }

    return (true);
}

//---------------------------------------------------------
// Procedure: OnConnectToServer()

bool ControlEngine::OnConnectToServer()
{
    registerVariables();
    return (true);
}

//---------------------------------------------------------
// Procedure: Iterate()
//            happens AppTick times per second

bool ControlEngine::Iterate()
{
    AppCastingMOOSApp::Iterate();

    PIDControlLoop();

    // Handle kill actuators
    if (m_kill_actuators)
    {
        m_corrective_speed = 0.0;
    }

    // Publish the control correctives.
    //  These will be consumed by an app that does vehicle-based actuator mapping

    lamss::hybrid_uuv::protobuf::Frontseat control_cmd_;
    control_cmd_.set_time(MOOSTime());
    control_cmd_.mutable_control_cmd()->set_corrective_roll(m_corrective_roll);
    control_cmd_.mutable_control_cmd()->set_corrective_heading(m_corrective_hdg);
    control_cmd_.mutable_control_cmd()->set_corrective_pitch(m_corrective_pitch);
    control_cmd_.mutable_control_cmd()->set_corrective_depth(m_corrective_depth);
    control_cmd_.mutable_control_cmd()->set_corrective_speed(m_corrective_speed);
    control_cmd_.mutable_control_cmd()->mutable_desired_course()->set_desired_speed(
        m_pose_desired.speed);
    control_cmd_.mutable_control_cmd()->mutable_desired_course()->set_desired_depth(
        m_pose_desired.depth);
    control_cmd_.mutable_control_cmd()->mutable_desired_course()->set_desired_heading(
        m_pose_desired.hdg);
    control_cmd_.mutable_control_cmd()->mutable_desired_course()->set_desired_pitch(
        m_pose_desired.pitch);
    control_cmd_.mutable_control_cmd()->set_vehicle_mode_id(m_vehicle_mode_id);
    std::string serialized;
    serialize_for_moos(&serialized, control_cmd_);
    Notify("CONTROL_COMMAND", serialized);

    // AppCastingMOOSApp::PostReport();
    return (true);
}

//---------------------------------------------------------
// Procedure: OnStartUp()
//            happens before connection is open

bool ControlEngine::OnStartUp()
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
        string line_csv = *p;
        string param_csv = toupper(biteStringX(line_csv, ':'));
        string value_csv = line_csv;

        bool handled = false;

        if (param == "imu_config_file")
        {
            handled = setConfig_imu_config_path(value);
        }
        if (param == "imu_positive_roll_to_stbd")
        {
            handled = setBooleanOnString(m_imu_postv_roll_stbd, value);
        }
        if (param == "imu_positive_pitch_nose_up")
        {
            handled = setBooleanOnString(m_imu_postv_pitch_up, value);
        }
        if (param == "imu_positive_heading_clockwise")
        {
            handled = setBooleanOnString(m_imu_postv_hdg_clock, value);
        }
        if (param == "desired_pitch_positive_nose_up")
        {
            handled = setBooleanOnString(m_desired_pitch_postv_nose_up, value);
        }
        if (param == "desired_roll_positive_to_stbd")
        {
            handled = setBooleanOnString(m_desired_roll_postv_to_stbd, value);
        }
        else if (param_csv == "ADD_VEHICLE_PITCH_LIMIT")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_VEHICLE_PITCH_LIMIT");
        }
        else if (param_csv == "ADD_ROLL_ACTUATOR_LIMIT")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_ROLL_ACTUATOR_LIMIT");
        }
        else if (param_csv == "ADD_HEADING_ACTUATOR_LIMIT")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_HEADING_ACTUATOR_LIMIT");
        }
        else if (param_csv == "ADD_PITCH_ACTUATOR_LIMIT")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_PITCH_ACTUATOR_LIMIT");
        }
        else if (param_csv == "ADD_SPEED_ACTUATOR_MAX")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_SPEED_ACTUATOR_MAX");
        }
        else if (param_csv == "ADD_SPEED_ACTUATOR_MIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_SPEED_ACTUATOR_MIN");
        }

        else if (param_csv == "ADD_ROLL_P_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_ROLL_P_GAIN");
        }
        else if (param_csv == "ADD_ROLL_I_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_ROLL_I_GAIN");
        }
        else if (param_csv == "ADD_ROLL_D_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_ROLL_D_GAIN");
        }
        else if (param_csv == "ADD_ROLL_MAX_INTEGRAL")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_ROLL_MAX_INTEGRAL");
        }

        else if (param_csv == "ADD_PITCH_P_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_PITCH_P_GAIN");
        }
        else if (param_csv == "ADD_PITCH_I_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_PITCH_I_GAIN");
        }
        else if (param_csv == "ADD_PITCH_D_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_PITCH_D_GAIN");
        }
        else if (param_csv == "ADD_PITCH_MAX_INTEGRAL")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_PITCH_MAX_INTEGRAL");
        }

        else if (param_csv == "ADD_DEPTH_P_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_DEPTH_P_GAIN");
        }
        else if (param_csv == "ADD_DEPTH_I_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_DEPTH_I_GAIN");
        }
        else if (param_csv == "ADD_DEPTH_D_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_DEPTH_D_GAIN");
        }
        else if (param_csv == "ADD_DEPTH_MAX_INTEGRAL")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_DEPTH_MAX_INTEGRAL");
        }

        else if (param_csv == "ADD_HEADING_P_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_HEADING_P_GAIN");
        }
        else if (param_csv == "ADD_HEADING_I_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_HEADING_I_GAIN");
        }
        else if (param_csv == "ADD_HEADING_D_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_HEADING_D_GAIN");
        }
        else if (param_csv == "ADD_HEADING_MAX_INTEGRAL")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_HEADING_MAX_INTEGRAL");
        }

        else if (param_csv == "ADD_SPEED_P_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_SPEED_P_GAIN");
        }
        else if (param_csv == "ADD_SPEED_I_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_SPEED_I_GAIN");
        }
        else if (param_csv == "ADD_SPEED_D_GAIN")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_SPEED_D_GAIN");
        }
        else if (param_csv == "ADD_SPEED_MAX_INTEGRAL")
        {
            handled = setConfig_add_mode_value_pair(value_csv, "ADD_SPEED_MAX_INTEGRAL");
        }

        if (!handled)
            reportUnhandledConfigWarning(orig);
    }

    // Let's cout the configs
    for (int n = 0; n < m_configs.size(); n++)
    {
        MODE_SPECIFIC_COFIGS* config_ = &m_configs[n];
        std::cout << "-------- mode ID: " << config_->mode_id << " ------------- \n";
        std::cout << "Roll gain P: " << config_->gains_roll.P << " \n";
        std::cout << "Roll gain I: " << config_->gains_roll.I << " \n";
        std::cout << "Roll gain D: " << config_->gains_roll.D << " \n";
        std::cout << "Roll gain max I: " << config_->gains_roll.max_integral << " \n";
        std::cout << "                                                            \n";
        std::cout << "Heading gain P: " << config_->gains_hdg.P << " \n";
        std::cout << "Heading gain I: " << config_->gains_hdg.I << " \n";
        std::cout << "Heading gain D: " << config_->gains_hdg.D << " \n";
        std::cout << "Heading gain max I: " << config_->gains_hdg.max_integral << " \n";
        std::cout << "                                                            \n";
        std::cout << "Pitch gain P: " << config_->gains_pitch.P << " \n";
        std::cout << "Pitch gain I: " << config_->gains_pitch.I << " \n";
        std::cout << "Pitch gain D: " << config_->gains_pitch.D << " \n";
        std::cout << "Pitch gain max I: " << config_->gains_pitch.max_integral << " \n";
        std::cout << "                                                            \n";
        std::cout << "Depth gain P: " << config_->gains_depth.P << " \n";
        std::cout << "Depth gain I: " << config_->gains_depth.I << " \n";
        std::cout << "Depth gain D: " << config_->gains_depth.D << " \n";
        std::cout << "Depth gain max I: " << config_->gains_depth.max_integral << " \n";
        std::cout << "                                                            \n";
        std::cout << "Speed gain P: " << config_->gains_speed.P << " \n";
        std::cout << "Speed gain I: " << config_->gains_speed.I << " \n";
        std::cout << "Speed gain D: " << config_->gains_speed.D << " \n";
        std::cout << "Speed gain max I: " << config_->gains_speed.max_integral << " \n";
        std::cout << "============================================================= \n";
    }

    registerVariables();
    return (true);
}

//---------------------------------------------------------
// Procedure: registerVariables()

void ControlEngine::registerVariables()
{
    AppCastingMOOSApp::RegisterVariables();
    Register("RAW_IMU_DATA", 0);
    Register("CORRECT_IMU_OFFSET_ROLL", 0);
    Register("CORRECT_IMU_OFFSET_PITCH", 0);
    Register("CORRECT_IMU_OFFSET_HEADING", 0);
    Register("RAW_DEPTH_DATA", 0);
    Register("DESIRED_COURSE", 0);
    Register("UPDATE_PID_GAINS", 0);
    Register("NAV_SPEED", 0);
    Register("KILL_ACTUATORS", 0);
    Register("VEHICLE_MODE", 0);
    Register("NAV_DEPTH", 0);

    Register("DESIRED_HEADING", 0);
    Register("DESIRED_SPEED", 0);
    Register("DESIRED_DEPTH", 0);
    Register("DESIRED_GLIDESLOPE", 0);
    Register("DESIRED_ROLL", 0);
}

//---------------------------------------------------------
// Procedure: setConfig_imu_config_path()
bool ControlEngine::setConfig_imu_config_path(std::string value)
{
    if (strContainsWhite(value))
        return false;
    m_imu_config_path = value;
    // m_imu_config_path.append("/imu_orientation.txt");
    std::cout << "IMU config path is: " << m_imu_config_path << " \n";

    // Read previously applied offsets and apply them
    // Read the IMU config file
    std::string line;
    ifstream configFile(m_imu_config_path);
    if (configFile.is_open())
    {
        while (getline(configFile, line))
        {
            // cout << line << '\n';
            double val = -1;
            if (MOOSValFromString(val, line, "roll"))
            {
                m_pose_offset.roll = val;
            }
            if (MOOSValFromString(val, line, "pitch"))
            {
                m_pose_offset.pitch = val;
            }
            if (MOOSValFromString(val, line, "heading"))
            {
                m_pose_offset.hdg = val;
            }
        }
        configFile.close();
        m_write_imu_config = true;
    }
    else
    {
        cout << "Unable to open the IMU config file! \n";
        m_write_imu_config = false;
        return false;
    }
    cout << "Roll offset = " << m_pose_offset.roll << '\n';
    cout << "Pitch offset = " << m_pose_offset.pitch << '\n';
    cout << "Heading offset = " << m_pose_offset.hdg << '\n';
    return true;
}

//---------------------------------------------------------
// Write the IMU offset to file for future reference
void ControlEngine::write_imu_offset(double roll, double pitch, double hdg)
{
    if (!m_write_imu_config)
        return;
    // Write to the IMU config file
    std::ofstream configFile;
    configFile.open(m_imu_config_path, std::ofstream::trunc);
    configFile << "roll=" << roll << "\n";
    configFile << "pitch=" << pitch << "\n";
    configFile << "heading=" << hdg << "\n";
    configFile.close();
}

//---------------------------------------------------------
// Procedure: setConfig_add_mode_value_pair()
bool ControlEngine::setConfig_add_mode_value_pair(std::string value_csv, std::string config_var)
{
    double dval = -1;
    int ival = -1;
    double value_ = 20;
    double id_ = 0;

    if (MOOSValFromString(dval, value_csv, "value"))
        value_ = dval;
    else
        return false;
    if (MOOSValFromString(ival, value_csv, "mode_id"))
        id_ = ival;

    // See if the mode_id already exists in m_configs vector
    bool mode_id_exists = false;
    for (int n = 0; n < m_configs.size(); n++)
    {
        MODE_SPECIFIC_COFIGS* config_ = &m_configs[n];
        if (config_->mode_id == id_)
        {
            if (!set_value_to_configvector(value_, n, config_var))
                return false;
            mode_id_exists = true;
            break;
        }
    }

    // If the mode id is not already in m_config
    if (!mode_id_exists)
    {
        MODE_SPECIFIC_COFIGS temp_config;
        // First create the mode id
        temp_config.mode_id = id_;
        m_configs.push_back(temp_config);
        // Now add the value
        if (!set_value_to_configvector(value_, m_configs.size() - 1, config_var))
            return false;
    }

    return true;
    // SR: Okay, yes, you are right. This is RIDICULOUS!! I regret not using Goby.
}
bool ControlEngine::set_value_to_configvector(double value, int n, std::string config_var)
{
    if (config_var == "ADD_VEHICLE_PITCH_LIMIT")
        m_configs[n].vehicle_pitch_limit = value;
    else if (config_var == "ADD_ROLL_ACTUATOR_LIMIT")
        m_configs[n].roll_actuator_limit = value;
    else if (config_var == "ADD_HEADING_ACTUATOR_LIMIT")
        m_configs[n].hdg_actuator_limit = value;
    else if (config_var == "ADD_PITCH_ACTUATOR_LIMIT")
        m_configs[n].pitch_actuator_limit = value;
    else if (config_var == "ADD_SPEED_ACTUATOR_MAX")
        m_configs[n].speed_actuator_max = value;
    else if (config_var == "ADD_SPEED_ACTUATOR_MIN")
        m_configs[n].speed_actuator_min = value;

    else if (config_var == "ADD_ROLL_P_GAIN")
        m_configs[n].gains_roll.P = value;
    else if (config_var == "ADD_ROLL_I_GAIN")
        m_configs[n].gains_roll.I = value;
    else if (config_var == "ADD_ROLL_D_GAIN")
        m_configs[n].gains_roll.D = value;
    else if (config_var == "ADD_ROLL_MAX_INTEGRAL")
        m_configs[n].gains_roll.max_integral = value;

    else if (config_var == "ADD_PITCH_P_GAIN")
        m_configs[n].gains_pitch.P = value;
    else if (config_var == "ADD_PITCH_I_GAIN")
        m_configs[n].gains_pitch.I = value;
    else if (config_var == "ADD_PITCH_D_GAIN")
        m_configs[n].gains_pitch.D = value;
    else if (config_var == "ADD_PITCH_MAX_INTEGRAL")
        m_configs[n].gains_pitch.max_integral = value;

    else if (config_var == "ADD_DEPTH_P_GAIN")
        m_configs[n].gains_depth.P = value;
    else if (config_var == "ADD_DEPTH_I_GAIN")
        m_configs[n].gains_depth.I = value;
    else if (config_var == "ADD_DEPTH_D_GAIN")
        m_configs[n].gains_depth.D = value;
    else if (config_var == "ADD_DEPTH_MAX_INTEGRAL")
        m_configs[n].gains_depth.max_integral = value;

    else if (config_var == "ADD_HEADING_P_GAIN")
        m_configs[n].gains_hdg.P = value;
    else if (config_var == "ADD_HEADING_I_GAIN")
        m_configs[n].gains_hdg.I = value;
    else if (config_var == "ADD_HEADING_D_GAIN")
        m_configs[n].gains_hdg.D = value;
    else if (config_var == "ADD_HEADING_MAX_INTEGRAL")
        m_configs[n].gains_hdg.max_integral = value;

    else if (config_var == "ADD_SPEED_P_GAIN")
        m_configs[n].gains_speed.P = value;
    else if (config_var == "ADD_SPEED_I_GAIN")
        m_configs[n].gains_speed.I = value;
    else if (config_var == "ADD_SPEED_D_GAIN")
        m_configs[n].gains_speed.D = value;
    else if (config_var == "ADD_SPEED_MAX_INTEGRAL")
        m_configs[n].gains_speed.max_integral = value;

    else
        return false;

    return true;
}

//---------------------------------------------------------
// Handle IMU data
void ControlEngine::handle_raw_imu(double rcvd_time,
                                   const lamss::hybrid_uuv::protobuf::EulerAngles& raw_imu_)
{
    m_pose_current.time = rcvd_time;

    if (std::isnan(raw_imu_.roll()) == false && std::isnan(raw_imu_.pitch()) == false &&
        std::isnan(raw_imu_.heading()) == false)
    {
        // Correcting the IMU offset
        m_pose_current.roll = (raw_imu_.roll() - m_pose_offset.roll); // positive roll to stbd
        if (!m_imu_postv_roll_stbd)
        {
            m_pose_current.roll = (-raw_imu_.roll() - m_pose_offset.roll); // positive roll to port
        }

        m_pose_current.pitch = (raw_imu_.pitch() - m_pose_offset.pitch); // positive pitch nose up
        if (!m_imu_postv_pitch_up)
        {
            m_pose_current.pitch =
                (-raw_imu_.pitch() - m_pose_offset.pitch); // positive pitch nose down
        }

        double corrected_heading =
            raw_imu_.heading() - m_pose_offset.hdg; // hdg increases clockwise
        if (!m_imu_postv_hdg_clock)
        {
            corrected_heading = -raw_imu_.heading() - m_pose_offset.hdg; // hdg increases counter
        }

        if (corrected_heading < 0)
        {
            corrected_heading = 360 + corrected_heading;
        }
        else if (corrected_heading > 360)
        {
            corrected_heading = corrected_heading - 360;
        }
        m_pose_current.hdg = (corrected_heading);

        // Republish the corrected IMU measurements for the use of other apps
        lamss::hybrid_uuv::protobuf::Frontseat corrected_imu_data_;
        corrected_imu_data_.set_time(m_pose_current.time);
        corrected_imu_data_.mutable_euler_angles()->set_sense_time(raw_imu_.sense_time());
        corrected_imu_data_.mutable_euler_angles()->set_roll(m_pose_current.roll);
        corrected_imu_data_.mutable_euler_angles()->set_pitch(m_pose_current.pitch);
        corrected_imu_data_.mutable_euler_angles()->set_heading(m_pose_current.hdg);
        std::string serialized;
        serialize_for_moos(&serialized, corrected_imu_data_);
        Notify("CORRECTED_IMU_DATA", serialized);

        // For debugging (this makes the life easier sometimes)
        Notify("VEHICLE_ROLL", m_pose_current.roll);
        Notify("VEHICLE_PITCH", m_pose_current.pitch);
        Notify("VEHICLE_HEADING", m_pose_current.hdg);
    }
}

//---------------------------------------------------------
// Handle DEPTH data
void ControlEngine::handle_raw_depth(double rcvd_time,
                                     const lamss::hybrid_uuv::protobuf::ADCData& raw_depth_)
{
    if (!std::isnan(raw_depth_.depth()))
    {
        m_pose_current.depth = raw_depth_.depth();
    }
}

//---------------------------------------------------------
// Handle desired course
void ControlEngine::handle_desired_course(double rcvd_time,
                                          const lamss::hybrid_uuv::protobuf::DesiredCourse& course_)
{
    if (course_.has_desired_depth())
    {
        if (!std::isnan(course_.desired_depth()))
        {
            m_pose_desired.depth = course_.desired_depth();

            // resetting error integral
            if (abs(m_pose_desired.depth - m_pose_desired_prev.depth) > 0)
                m_error_depth.error_integral = 0.0;
            m_pose_desired_prev.depth = m_pose_desired.depth;
        }
    }

    if (course_.has_desired_speed())
    {
        if (!std::isnan(course_.desired_speed()))
        {
            m_pose_desired.speed = course_.desired_speed();

            // resetting error integral
            if (abs(m_pose_desired.speed - m_pose_desired_prev.speed) > 0)
                m_error_speed.error_integral = 0.0;
            m_pose_desired_prev.speed = m_pose_desired.speed;
        }
    }

    if (course_.has_desired_heading())
    {
        if (!std::isnan(course_.desired_heading()))
        {
            m_pose_desired.hdg = course_.desired_heading();

            // resetting error integral
            if (abs(m_pose_desired.hdg - m_pose_desired_prev.hdg) > 0)
                m_error_hdg.error_integral = 0.0;
            m_pose_desired_prev.hdg = m_pose_desired.hdg;
        }
    }

    if (course_.has_desired_roll() && m_use_roll_cmds)
    {
        if (!std::isnan(course_.desired_roll()))
        {
            m_pose_desired.roll = course_.desired_roll();
            if (!m_desired_roll_postv_to_stbd)
            {
                m_pose_desired.roll = -course_.desired_roll();
            }

            // resetting error integral
            if (abs(m_pose_desired.roll - m_pose_desired_prev.roll) > 0)
                m_error_roll.error_integral = 0.0;
            m_pose_desired_prev.roll = m_pose_desired.roll;
        }
    }

    if (course_.has_desired_pitch() && m_use_pitch_cmds)
    {
        if (!std::isnan(course_.desired_pitch()))
        {
            m_pose_desired.pitch = course_.desired_pitch();
            if (!m_desired_pitch_postv_nose_up)
            {
                m_pose_desired.pitch = -course_.desired_pitch();
            }

            // resetting error integral
            if (abs(m_pose_desired.pitch - m_pose_desired_prev.pitch) > 0)
                m_error_pitch.error_integral = 0.0;
            m_pose_desired_prev.pitch = m_pose_desired.pitch;
        }
    }
}

//---------------------------------------------------------
// Handle PID gain updates
void ControlEngine::handle_update_pid_gains(double rcvd_time,
                                            const lamss::hybrid_uuv::protobuf::UpdatePID& pid_)
{
    for (int n = 0; n < m_configs.size(); n++)
    {
        MODE_SPECIFIC_COFIGS* config_ = &m_configs[n];
        if (config_->mode_id == pid_.mode_id())
        {
            MOOSTrace("PID Update with mode ID = %i \n", pid_.mode_id());
            if (pid_.has_roll_kp() && !std::isnan(pid_.roll_kp()))
            {
                m_configs[n].gains_roll.P = pid_.roll_kp();
                MOOSTrace("roll p gain = %f \n", m_configs[n].gains_roll.P);
            }
            if (pid_.has_roll_ki() && !std::isnan(pid_.roll_ki()))
            {
                m_configs[n].gains_roll.I = pid_.roll_ki();
                MOOSTrace("roll i gain = %f \n", m_configs[n].gains_roll.I);
            }
            if (pid_.has_roll_kd() && !std::isnan(pid_.roll_kd()))
            {
                m_configs[n].gains_roll.D = pid_.roll_kd();
                MOOSTrace("roll d gain = %f \n", m_configs[n].gains_roll.D);
            }
            if (pid_.has_roll_ti() && !std::isnan(pid_.roll_ti()))
            {
                m_configs[n].gains_roll.max_integral = pid_.roll_ti();
                MOOSTrace("roll max integral = %f \n", m_configs[n].gains_roll.max_integral);
            }

            if (pid_.has_heading_kp() && !std::isnan(pid_.heading_kp()))
            {
                m_configs[n].gains_hdg.P = pid_.heading_kp();
                MOOSTrace("heading p gain = %f \n", m_configs[n].gains_hdg.P);
            }
            if (pid_.has_heading_ki() && !std::isnan(pid_.heading_ki()))
            {
                m_configs[n].gains_hdg.I = pid_.heading_ki();
                MOOSTrace("heading i gain = %f \n", m_configs[n].gains_hdg.I);
            }
            if (pid_.has_heading_kd() && !std::isnan(pid_.heading_kd()))
            {
                m_configs[n].gains_hdg.D = pid_.heading_kd();
                MOOSTrace("heading d gain = %f \n", m_configs[n].gains_hdg.D);
            }
            if (pid_.has_heading_ti() && !std::isnan(pid_.heading_ti()))
            {
                m_configs[n].gains_hdg.max_integral = pid_.heading_ti();
                MOOSTrace("heading max integral = %f \n", m_configs[n].gains_hdg.max_integral);
            }

            if (pid_.has_depth_kp() && !std::isnan(pid_.depth_kp()))
            {
                m_configs[n].gains_depth.P = pid_.depth_kp();
                MOOSTrace("depth p gain = %f \n", m_configs[n].gains_depth.P);
            }
            if (pid_.has_depth_ki() && !std::isnan(pid_.depth_ki()))
            {
                m_configs[n].gains_depth.I = pid_.depth_ki();
                MOOSTrace("depth i gain = %f \n", m_configs[n].gains_depth.I);
            }
            if (pid_.has_depth_kd() && !std::isnan(pid_.depth_kd()))
            {
                m_configs[n].gains_depth.D = pid_.depth_kd();
                MOOSTrace("depth d gain = %f \n", m_configs[n].gains_depth.D);
            }
            if (pid_.has_depth_ti() && !std::isnan(pid_.depth_ti()))
            {
                m_configs[n].gains_depth.max_integral = pid_.depth_ti();
                MOOSTrace("depth max integral = %f \n", m_configs[n].gains_depth.max_integral);
            }

            if (pid_.has_pitch_kp() && !std::isnan(pid_.pitch_kp()))
            {
                m_configs[n].gains_pitch.P = pid_.pitch_kp();
                MOOSTrace("pitch p gain = %f \n", m_configs[n].gains_pitch.P);
            }
            if (pid_.has_pitch_ki() && !std::isnan(pid_.pitch_ki()))
            {
                m_configs[n].gains_pitch.I = pid_.pitch_ki();
                MOOSTrace("pitch i gain = %f \n", m_configs[n].gains_pitch.I);
            }
            if (pid_.has_pitch_kd() && !std::isnan(pid_.pitch_kd()))
            {
                m_configs[n].gains_pitch.D = pid_.pitch_kd();
                MOOSTrace("pitch d gain = %f \n", m_configs[n].gains_pitch.D);
            }
            if (pid_.has_pitch_ti() && !std::isnan(pid_.pitch_ti()))
            {
                m_configs[n].gains_pitch.max_integral = pid_.pitch_ti();
                MOOSTrace("pitch max integral = %f \n", m_configs[n].gains_pitch.max_integral);
            }

            if (pid_.has_speed_kp() && !std::isnan(pid_.speed_kp()))
            {
                m_configs[n].gains_speed.P = pid_.speed_kp();
                MOOSTrace("speed p gain = %f \n", m_configs[n].gains_speed.P);
            }
            if (pid_.has_speed_ki() && !std::isnan(pid_.speed_ki()))
            {
                m_configs[n].gains_speed.I = pid_.speed_ki();
                MOOSTrace("speed i gain = %f \n", m_configs[n].gains_speed.I);
            }
            if (pid_.has_speed_kd() && !std::isnan(pid_.speed_kd()))
            {
                m_configs[n].gains_speed.D = pid_.speed_kd();
                MOOSTrace("speed d gain = %f \n", m_configs[n].gains_speed.D);
            }
            if (pid_.has_speed_ti() && !std::isnan(pid_.speed_ti()))
            {
                m_configs[n].gains_speed.max_integral = pid_.speed_ti();
                MOOSTrace("speed max integral = %f \n", m_configs[n].gains_speed.max_integral);
            }
        }
    }
}

//---------------------------------------------------------
// Handle DEPTH data
void ControlEngine::handle_vehicle_mode(double rcvd_time,
                                        const lamss::hybrid_uuv::protobuf::VehicleMode& veh_mode_)
{
    if (m_vehicle_mode_id != veh_mode_.mode_id())
    {
        // Mode has changed. Reset integrated errors
        m_error_roll.error_integral = 0.0;
        m_error_hdg.error_integral = 0.0;
        m_error_depth.error_integral = 0.0;
        m_error_pitch.error_integral = 0.0;
        m_error_speed.error_integral = 0.0;
    }
    m_vehicle_mode_id = veh_mode_.mode_id();
    if (veh_mode_.has_mode_name())
    {
        m_vehicle_mode_name = veh_mode_.mode_name();
    }

    if (veh_mode_.has_use_pitch_commands())
    {
        m_use_pitch_cmds = veh_mode_.use_pitch_commands();
    }
}

//---------------------------------------------------------
// PID control loop
void ControlEngine::PIDControlLoop()
{
    // Copy the PID gain set for the current vehicle mode
    MODE_SPECIFIC_COFIGS current_config;
    for (int n = 0; n < m_configs.size(); n++)
    {
        MODE_SPECIFIC_COFIGS* config_ = &m_configs[n];
        if (config_->mode_id == m_vehicle_mode_id)
        {
            current_config = m_configs[n];
        }
    }

    // Finally let's handle the actual PID business

    // ROLL CONTROLLER ----------------------------
    m_error_roll.error = (m_pose_desired.roll - m_pose_current.roll);
    // MOOSTrace("PID: roll error = %f \n",m_error_roll.error);
    Notify("PID_ROLL_ERROR", m_error_roll.error);

    // calculating roll error integral
    m_error_roll.error_integral += m_error_roll.error;
    m_error_roll.error_integral =
        vclip(m_error_roll.error_integral, -current_config.gains_roll.max_integral,
              current_config.gains_roll.max_integral);

    // calculating PID
    PID roll_pid_values;
    roll_pid_values.P = current_config.gains_roll.P * m_error_roll.error;
    roll_pid_values.I = current_config.gains_roll.I * m_error_roll.error_integral;
    roll_pid_values.D =
        current_config.gains_roll.D * (m_error_roll.error - m_error_roll.error_previous);

    m_corrective_roll = roll_pid_values.P + roll_pid_values.I + roll_pid_values.D;
    m_corrective_roll = vclip(m_corrective_roll, -current_config.roll_actuator_limit,
                              current_config.roll_actuator_limit);
    Notify("PID_CORRECTIVE_ROLL", m_corrective_roll); // +ve corrective will roll towards stbd
    // -----------------------------------------------

    // HEADING CONTROLLER ----------------------------
    m_error_hdg.error = (m_pose_desired.hdg - m_pose_current.hdg);
    // MOOSTrace("PID: heading error = %f \n",m_error_hdg.error);
    Notify("PID_HEADING_ERROR", m_error_hdg.error);
    //
    if (m_error_hdg.error > 180)
    {
        m_error_hdg.error = m_error_hdg.error - 360;
    }
    else if (m_error_hdg.error < -180)
    {
        m_error_hdg.error = m_error_hdg.error + 360;
    }
    // calculating roll error integral
    m_error_hdg.error_integral += m_error_hdg.error;
    m_error_hdg.error_integral =
        vclip(m_error_hdg.error_integral, -current_config.gains_hdg.max_integral,
              current_config.gains_hdg.max_integral);

    // calculating PID
    PID heading_pid_values;
    heading_pid_values.P = current_config.gains_hdg.P * m_error_hdg.error;
    heading_pid_values.I = current_config.gains_hdg.I * m_error_hdg.error_integral;
    heading_pid_values.D =
        current_config.gains_hdg.D * (m_error_hdg.error - m_error_hdg.error_previous);

    // +ve should increase heading
    m_corrective_hdg = heading_pid_values.P + heading_pid_values.I + heading_pid_values.D;
    m_corrective_hdg = vclip(m_corrective_hdg, -current_config.hdg_actuator_limit,
                             current_config.hdg_actuator_limit);
    Notify("PID_CORRECTIVE_HEADING", m_corrective_hdg); // +ve should increase heading
    // -----------------------------------------------

    // DEPTH CONTROLLER ----------------------------
    m_error_depth.error = (m_pose_desired.depth - m_pose_current.depth);
    MOOSTrace("Depth error = %f \n", m_error_depth.error);
    Notify("PID_DEPTH_ERROR", m_error_depth.error);

    // calculating roll error integral
    m_error_depth.error_integral += m_error_depth.error;
    m_error_depth.error_integral =
        vclip(m_error_depth.error_integral, -current_config.gains_depth.max_integral,
              current_config.gains_depth.max_integral);

    // calculating PID
    PID depth_pid_values;
    depth_pid_values.P = current_config.gains_depth.P * m_error_depth.error;
    depth_pid_values.I = current_config.gains_depth.I * m_error_depth.error_integral;
    depth_pid_values.D =
        current_config.gains_depth.D * (m_error_depth.error - m_error_depth.error_previous);

    // +ve should increase depth
    m_corrective_depth = depth_pid_values.P + depth_pid_values.I + depth_pid_values.D;
    Notify("PID_CORRECTIVE_DEPTH", m_corrective_depth);
    cout << "Depth corrective = " << m_corrective_depth << '\n';

    // depth correction becomes the desired pitch
    if (!m_use_pitch_cmds)
    {
        m_pose_desired.pitch = -1 * m_corrective_depth;
        m_pose_desired.pitch = vclip(m_pose_desired.pitch, -current_config.vehicle_pitch_limit,
                                     current_config.vehicle_pitch_limit);
        cout << "Using depth corrective as desired pitch \n";
    }
    Notify("PID_DESIRED_PITCH", m_pose_desired.pitch);
    // -----------------------------------------------

    // PITCH CONTROLLER ----------------------------
    m_error_pitch.error = (m_pose_desired.pitch - m_pose_current.pitch);
    MOOSTrace("Pitch error = %f \n", m_error_pitch.error);
    cout << "Current pitch = " << m_pose_current.pitch << '\n';
    Notify("PID_PITCH_ERROR", m_error_pitch.error);

    // calculating roll error integral
    m_error_pitch.error_integral += m_error_pitch.error;
    m_error_pitch.error_integral =
        vclip(m_error_pitch.error_integral, -current_config.gains_pitch.max_integral,
              current_config.gains_pitch.max_integral);

    // calculating PID
    PID pitch_pid_values;
    pitch_pid_values.P = current_config.gains_pitch.P * m_error_pitch.error;
    pitch_pid_values.I = current_config.gains_pitch.I * m_error_pitch.error_integral;
    pitch_pid_values.D =
        current_config.gains_pitch.D * (m_error_pitch.error - m_error_pitch.error_previous);
    // +ve should pitch nose up
    m_corrective_pitch = pitch_pid_values.P + pitch_pid_values.I + pitch_pid_values.D;
    m_corrective_pitch = vclip(m_corrective_pitch, -current_config.pitch_actuator_limit,
                               current_config.pitch_actuator_limit);
    Notify("PID_CORRECTIVE_PITCH", m_corrective_pitch); // +ve should pitch nose up
    cout << "Pitch corrective = " << m_corrective_pitch << '\n';
    // ----------------------------

    // SPEED CONTROLLER ----------------------------
    m_error_speed.error = (m_pose_desired.speed - m_pose_current.speed);
    // MOOSTrace("PID: speed error = %f \n",m_error_speed.error);
    Notify("PID_SPEED_ERROR", m_error_speed.error);

    // calculating roll error integral
    m_error_speed.error_integral += m_error_speed.error;
    m_error_speed.error_integral =
        vclip(m_error_speed.error_integral, -current_config.gains_speed.max_integral,
              current_config.gains_speed.max_integral);

    // calculating PID
    PID speed_pid_values;
    speed_pid_values.P = current_config.gains_speed.P * m_error_speed.error;
    speed_pid_values.I = current_config.gains_speed.I * m_error_speed.error_integral;
    speed_pid_values.D =
        current_config.gains_speed.D * (m_error_speed.error - m_error_speed.error_previous);
    // +ve should speed up
    m_corrective_speed = speed_pid_values.P + speed_pid_values.I + speed_pid_values.D;
    m_corrective_speed = vclip(m_corrective_speed, current_config.speed_actuator_min,
                               current_config.speed_actuator_max);
    Notify("PID_CORRECTIVE_SPEED", m_corrective_speed);
    // -----------------------------------------------

    // Update previous errors
    m_error_roll.error_previous = m_error_roll.error;
    m_error_hdg.error_previous = m_error_hdg.error;
    m_error_depth.error_previous = m_error_depth.error;
    m_error_pitch.error_previous = m_error_pitch.error;
    m_error_speed.error_previous = m_error_speed.error;
}

//------------------------------------------------------------
// Procedure: buildReport()

bool ControlEngine::buildReport()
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
