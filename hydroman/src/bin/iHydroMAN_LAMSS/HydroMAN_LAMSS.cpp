/************************************************************/
/*    NAME: Supun Randeni                                              */
/*    ORGN: MIT                                             */
/*    FILE: HydroMAN_LAMSS.cpp                                        */
/*    DATE:                                                 */
/************************************************************/

#include "HydroMAN_LAMSS.h"
#include "MBUtils.h"
#include <iterator>

using namespace std;

//---------------------------------------------------------
// Constructor

HydroMAN_LAMSS::HydroMAN_LAMSS()
{
    m_new_origin = false;
    gps_locked = false;
    utm_datum_update_cnt = 0;
}

//---------------------------------------------------------
// Destructor

HydroMAN_LAMSS::~HydroMAN_LAMSS() {}

//---------------------------------------------------------
// Procedure: OnNewMail

bool HydroMAN_LAMSS::OnNewMail(MOOSMSG_LIST& NewMail)
{
    MOOSMSG_LIST::iterator p;

    for (p = NewMail.begin(); p != NewMail.end(); p++)
    {
        CMOOSMsg& msg = *p;
        string key = msg.GetKey();
        double dval = msg.GetDouble();
        string sval = msg.GetString();

        if (key == "IFS_DATA_IN")
        {
            handle_ifs_data(msg);
        }
        if (key == "IFS_RAW_IN")
        {
            handle_ifs_raw(msg);
        }
        if (key == "HYDROMAN_ICEX_TRACK_UPDATE")
        {
            handle_icex_vehicle_tracking_msg(msg);
        }
        if (key == "VEHICLE_NAME")
        {
            m_vehicle_name = sval;
        }

        // Dynamic UTM support
        if (key == "LAT_ORIGIN")
        {
            m_lat_origin = dval;
            m_new_origin = true;
        }
        if (key == "LONG_ORIGIN")
        {
            m_lon_origin = dval;
            m_new_origin = true;
        }
        if (m_new_origin)
        {
            handle_utm_update(msg);
            m_new_origin = false;
        }

        if (key == "GLIDER_MODE" && m_is_hydroman3)
        {
            if (tolower(msg.GetString()) == "active")
                handle_glider_mode(true);
            else
                handle_glider_mode(false);
        }
        if (key == "ACTUATOR_DATA")
        {
            lamss::hybrid_uuv::protobuf::Sim raw_msg_;
            parse_for_moos(msg.GetString(), &raw_msg_);
            if (raw_msg_.has_act_data() && m_is_hydroman3)
            {
                handle_actuator_data(raw_msg_.time(), raw_msg_.act_data());
            }
        }
    }
    return (true);
}

//---------------------------------------------------------
// Procedure: OnConnectToServer

bool HydroMAN_LAMSS::OnConnectToServer()
{
    RegisterVariables();
    return (true);
}

//---------------------------------------------------------
// Procedure: Iterate()
//            happens AppTick times per second

bool HydroMAN_LAMSS::Iterate()
{
    if (client_->connected())
    {
        io_.poll();
    }
    else
    {
        std::cout << "Disconnected from HydroMAN gateway.. \n";
        // Try to reconnect
        // TO DO - IF WE RECONNECTED, WE NEED TO MAKE SURE NAV SOLUTION CONTINUES SMOOTHLY
        client_->connect(m_hm_gateway_ip_str, m_hm_gateway_port);
        try
        {
            io_.poll();
        }
        catch (boost::system::error_code& ec)
        {
            std::cout << "Trying to reconnect to HydroMAN gateway. Error = " << ec << "\n";
        }
    }

    return (true);
}

//---------------------------------------------------------
// Procedure: OnStartUp()
//            happens before connection is open

bool HydroMAN_LAMSS::OnStartUp()
{
    list<string> sParams;
    m_MissionReader.EnableVerbatimQuoting(false);
    if (m_MissionReader.GetConfiguration(GetAppName(), sParams))
    {
        list<string>::iterator p;
        for (p = sParams.begin(); p != sParams.end(); p++)
        {
            string line = *p;
            string param = tolower(biteStringX(line, '='));
            string value = line;
        }
    }

    string sVal;

    if (m_MissionReader.GetValue("is_hydroman3", sVal))
    {
        setBooleanOnString(m_is_hydroman3, sVal);
    }

    // Vehicle modes
    if (m_MissionReader.GetValue("glider_mode_id", sVal))
    {
        if (!setIntOnString(m_glider_mode_id, sVal))
        {
            std::cout << "WARNING - glider_mode_id is not configured. Using the default value of: "
                      << m_glider_mode_id << " \n";
        }
    }
    if (m_MissionReader.GetValue("propelled_mode_id", sVal))
    {
        if (!setIntOnString(m_prop_mode_id, sVal))
        {
            std::cout
                << "WARNING - propelled_mode_id is not configured. Using the default value of: "
                << m_prop_mode_id << " \n";
        }
    }

    // Configuring the Actuator IDs
    if (m_MissionReader.GetValue("vehicle_type", sVal))
    {
        m_vehicle_type = tolower(sVal);
    }

    // Reading the actuator IDs
    if (m_MissionReader.GetValue("actuator_id_main_propeller", sVal))
    {
        if (!setIntOnString(m_act_id_prop, sVal))
        {
            std::cout << "WARNING - actuator_id_main_propeller is not configured. Using the "
                         "default value of: "
                      << m_act_id_prop << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_top_rudder", sVal))
    {
        if (!setIntOnString(m_act_id_top_rud, sVal))
        {
            std::cout << "WARNING - actuator_id_upper_rudder is not configured. Using the default "
                         "value of: "
                      << m_act_id_top_rud << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_bottom_rudder", sVal))
    {
        if (!setIntOnString(m_act_id_btm_rud, sVal))
        {
            std::cout << "WARNING - actuator_id_lower_rudder is not configured. Using the default "
                         "value of: "
                      << m_act_id_btm_rud << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_port_elevator", sVal))
    {
        if (!setIntOnString(m_act_id_port_elv, sVal))
        {
            std::cout << "WARNING - actuator_id_port_elevator is not configured. Using the default "
                         "value of: "
                      << m_act_id_port_elv << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_stbd_elevator", sVal))
    {
        if (!setIntOnString(m_act_id_stbd_elv, sVal))
        {
            std::cout << "WARNING - actuator_id_stbd_elevator is not configured. Using the default "
                         "value of: "
                      << m_act_id_stbd_elv << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_fwd_trimtank", sVal))
    {
        if (!setIntOnString(m_act_id_fwd_tt, sVal))
        {
            std::cout << "WARNING - actuator_id_fwd_trimtank is not configured. Using the default "
                         "value of: "
                      << m_act_id_fwd_tt << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_aft_trimtank", sVal))
    {
        if (!setIntOnString(m_act_id_aft_tt, sVal))
        {
            std::cout << "WARNING - actuator_id_aft_trimtank is not configured. Using the default "
                         "value of: "
                      << m_act_id_aft_tt << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_port_thruster", sVal))
    {
        if (!setIntOnString(m_act_id_port_thrust, sVal))
        {
            std::cout << "WARNING - actuator_id_port_thruster is not configured. Using the default "
                         "value of: "
                      << m_act_id_port_thrust << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_stbd_thruster", sVal))
    {
        if (!setIntOnString(m_act_id_stbd_thrust, sVal))
        {
            std::cout << "WARNING - actuator_id_stbd_thruster is not configured. Using the default "
                         "value of: "
                      << m_act_id_stbd_thrust << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_fwd_port_trimtank", sVal))
    {
        if (!setIntOnString(m_act_id_fwdport_tt, sVal))
        {
            std::cout << "WARNING - actuator_id_fwd_port_trimtank is not configured. Using the "
                         "default value of: "
                      << m_act_id_fwdport_tt << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_fwd_stbd_trimtank", sVal))
    {
        if (!setIntOnString(m_act_id_fwdstbd_tt, sVal))
        {
            std::cout << "WARNING - actuator_id_fwd_stbd_trimtank is not configured. Using the "
                         "default value of: "
                      << m_act_id_fwdstbd_tt << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_aft_port_trimtank", sVal))
    {
        if (!setIntOnString(m_act_id_aftport_tt, sVal))
        {
            std::cout << "WARNING - actuator_id_aft_port_trimtank is not configured. Using the "
                         "default value of: "
                      << m_act_id_aftport_tt << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_aft_stbd_trimtank", sVal))
    {
        if (!setIntOnString(m_act_id_aftstbd_tt, sVal))
        {
            std::cout << "WARNING - actuator_id_aft_stbd_trimtank is not configured. Using the "
                         "default value of: "
                      << m_act_id_aftstbd_tt << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_port_canard", sVal))
    {
        if (!setIntOnString(m_act_id_port_canard, sVal))
        {
            std::cout << "WARNING - actuator_id_port_canard is not configured. Using the default "
                         "value of: "
                      << m_act_id_port_canard << " \n";
        }
    }
    if (m_MissionReader.GetValue("actuator_id_stbd_canard", sVal))
    {
        if (!setIntOnString(m_act_id_stbd_canard, sVal))
        {
            std::cout << "WARNING - actuator_id_stbd_canard is not configured. Using the default "
                         "value of: "
                      << m_act_id_stbd_canard << " \n";
        }
    }
    // Gateway TCP related configs
    if (m_MissionReader.GetValue("hydroman_gateway_port", sVal))
    {
        m_hm_gateway_port = atoi(sVal.c_str());
        std::cout << "  HydroMAN gateway TCP port =  " << m_hm_gateway_port << " \n";
    }
    else
    {
        std::cout << "HydroMAN gateway TCP port is not specified! - FAIL \n";
        return false;
    }

    if (m_MissionReader.GetValue("hydroman_gateway_ip", sVal))
    {
        m_hm_gateway_ip_str = sVal;
        std::cout << "  HydroMAN gateway IP address =  " << m_hm_gateway_ip_str.c_str() << " \n";

        // Check if this string contains an IP address
        boost::system::error_code err_code_;
        asio::ip::address hm_gateway_ip =
            asio::ip::address::from_string(m_hm_gateway_ip_str, err_code_);

        if (err_code_.value() != 0)
        {
            // Provided IP address is invalid. Breaking execution.
            std::cout << "Failed to parse the hydroman_client_ip address. Error code = "
                      << err_code_.value() << ". Message: " << err_code_.message() << " \n";
            return (false);
        }
    }

    // Connect to iHydroMAN_Gateway
    connectToiHydroMAN_Gateway();

    // Define handles for message types coming through the interface
    defineIncomingInterfaceMsges();

    //Initialize m_Geodesy from lat lon origin in .moos file
    double dfLatOrigin;
    double dfLongOrigin;

    if (m_MissionReader.GetValue("LatOrigin", sVal))
    {
        dfLatOrigin = atof(sVal.c_str());
        std::cout << "  LatOrigin  = " << dfLatOrigin << " \n";
    }
    else
    {
        std::cout << "LatOrigin not specified in mission file - FAIL \n";
        return false;
    }

    if (m_MissionReader.GetValue("LongOrigin", sVal))
    {
        dfLongOrigin = atof(sVal.c_str());
        std::cout << "  LongOrigin  = " << dfLongOrigin << " \n";
    }
    else
    {
        std::cout << "LongOrigin not specified in mission file - FAIL \n";
        return false;
    }
    if (!m_Geodesy.Initialise(dfLatOrigin, dfLongOrigin))
    {
        std::cout << "Geodesy Init inside pTargetSim failed - FAIL \n";
        return false;
    }
    //Done initializaing m_Geodesy

    RegisterVariables();
    return (true);
}

//---------------------------------------------------------
// Procedure: RegisterVariables

void HydroMAN_LAMSS::RegisterVariables()
{
    Register("LAT_ORIGIN", 0);
    Register("LONG_ORIGIN", 0);
    Register("IFS_DATA_IN", 0);
    Register("IFS_RAW_IN", 0);
    Register("HYDROMAN_ICEX_TRACK_UPDATE", 0);
    Register("VEHICLE_NAME", 0);

    // HydroMAN 3.0 related
    Register("GLIDER_MODE", 0);
    Register("ACTUATOR_DATA", 0);
}

//---------------------------------------------------------
void HydroMAN_LAMSS::connectToiHydroMAN_Gateway()
{
    bool printed_loop_error = false;
    std::cout << "Connecting to the HydroMAN gateway.. \n";
    client_->connect(m_hm_gateway_ip_str, m_hm_gateway_port);
    while (!client_->connected())
    {
        client_->connect(m_hm_gateway_ip_str, m_hm_gateway_port);
        usleep(10000);
        try
        {
            io_.poll();
        }
        catch (boost::system::error_code& ec)
        {
            if (!printed_loop_error)
            {
                std::cout << "Looping until I connect to HydroMAN gateway. Error = " << ec << "\n";
                printed_loop_error = true;
            }
        }
    }
    std::cout << "Connected to HydroMAN gateway. \n \n";
}

//---------------------------------------------------------
// Define handles for message types coming through the interface
void HydroMAN_LAMSS::defineIncomingInterfaceMsges()
{
    client_->read_callback<hydroman::interface::DataFromHydroMAN>(
        [this](const hydroman::interface::DataFromHydroMAN& msg,
               const boost::asio::ip::tcp::endpoint& ep)
        { handle_DataFromHydroMAN_interfaceMsges(msg, ep); });
}

//---------------------------------------------------------
// Define handles for message types coming through the interface
void HydroMAN_LAMSS::handle_DataFromHydroMAN_interfaceMsges(
    const hydroman::interface::DataFromHydroMAN& msg, const boost::asio::ip::tcp::endpoint& ep)
{
    std::cout << "Data received from HydroMAN: " << ep << std::endl;
    std::cout << "Message: " << msg.ShortDebugString() << std::endl;
    Notify("I_HYDROMAN_RAW_IN", msg.ShortDebugString());

    // Handling HydroMAN nav solution
    if (msg.has_nav())
    {
        double veh_x{0}, veh_y{0};
        if (!std::isnan(msg.nav().lat()) && !std::isnan(msg.nav().lon()) &&
            !std::isnan(msg.nav().depth()) && !std::isnan(msg.nav().vel_u()) &&
            !std::isnan(msg.nav().roll()) && !std::isnan(msg.nav().pitch()) &&
            !std::isnan(msg.nav().heading()))
        {
            m_Geodesy.LatLong2LocalUTM(msg.nav().lat(), msg.nav().lon(), veh_y, veh_x);
            if (!std::isnan(veh_x) && !std::isnan(veh_y))
            {
                goby::middleware::frontseat::protobuf::NodeStatus hydroman_nav_solution;
                hydroman_nav_solution.set_time(msg.time());
                hydroman_nav_solution.set_name(m_vehicle_name);
                hydroman_nav_solution.mutable_local_fix()->set_x(veh_x);
                hydroman_nav_solution.mutable_local_fix()->set_y(veh_y);
                hydroman_nav_solution.mutable_global_fix()->set_lon(msg.nav().lon());
                hydroman_nav_solution.mutable_global_fix()->set_lat(msg.nav().lat());
                hydroman_nav_solution.mutable_local_fix()->set_z(-1 * msg.nav().depth());
                hydroman_nav_solution.mutable_global_fix()->set_depth(msg.nav().depth());
                hydroman_nav_solution.mutable_global_fix()->set_altitude(m_altitude);
                hydroman_nav_solution.mutable_speed()->set_over_ground(msg.nav().vel_u());
                hydroman_nav_solution.mutable_pose()->set_heading(msg.nav().heading());
                hydroman_nav_solution.mutable_pose()->set_pitch(msg.nav().pitch());
                hydroman_nav_solution.mutable_pose()->set_roll(msg.nav().roll());

                if (msg.nav().has_pos_source())
                {
                    if (msg.nav().pos_source() == hydroman::interface::NAV::UNKNOWN)
                        hydroman_nav_solution.mutable_source()->set_position(
                            goby::middleware::frontseat::protobuf::Source::
                                INERTIAL_NAVIGATION_SYSTEM);
                    if (msg.nav().pos_source() == hydroman::interface::NAV::GPS)
                        hydroman_nav_solution.mutable_source()->set_position(
                            goby::middleware::frontseat::protobuf::Source::GPS);
                    if (msg.nav().pos_source() == hydroman::interface::NAV::MODEL)
                        hydroman_nav_solution.mutable_source()->set_position(
                            goby::middleware::frontseat::protobuf::Source::
                                INERTIAL_NAVIGATION_SYSTEM);
                }
                std::string serialized;
                serialize_for_moos(&serialized, hydroman_nav_solution);
                Notify("HYDROMAN_NAV_DATA", serialized);

                // publish a node report of IFS data in oder to display in PMV
                NodeRecord node_report(m_vehicle_name + "_HM", "AUV");
                node_report.setTimeStamp(msg.time());
                node_report.setX(veh_x);
                node_report.setY(veh_y);
                node_report.setLat(msg.nav().lat());
                node_report.setLon(msg.nav().lon());
                node_report.setDepth(msg.nav().depth());
                node_report.setSpeed(msg.nav().vel_u());
                node_report.setHeading(msg.nav().heading());
                Notify("NODE_REPORT_LOCAL", node_report.getSpec());
            }
        }
    }

    // Handling MOOS_PUBLISH messages
    if (msg.has_moos_publish())
    {
        if (msg.moos_publish().has_msg_name() && msg.moos_publish().has_msg_string())
        {
            Notify(msg.moos_publish().msg_name(), msg.moos_publish().msg_string());
        }
        else if (msg.moos_publish().has_msg_name() && msg.moos_publish().has_msg_double())
        {
            Notify(msg.moos_publish().msg_name(), msg.moos_publish().msg_double());
        }
    }
}

//---------------------------------------------------------
// Handle IFS Data
void HydroMAN_LAMSS::handle_ifs_data(const CMOOSMsg& msg)
{
    goby::middleware::frontseat::protobuf::InterfaceData data;
    parse_for_moos(msg.GetString(), &data);

    if (data.has_node_status())
    {
        goby::middleware::frontseat::protobuf::NodeStatus last_nav_;
        last_nav_ = data.node_status();

        // IMU data
        hydroman::interface::DataToHydroMAN imu_data_;
        imu_data_.set_time(MOOSTime());
        imu_data_.mutable_imu_data()->set_roll(last_nav_.pose().roll());
        imu_data_.mutable_imu_data()->set_pitch(last_nav_.pose().pitch());
        imu_data_.mutable_imu_data()->set_heading(last_nav_.pose().heading());
        if (client_->connected() && imu_data_.has_imu_data())
        {
            client_->write(imu_data_);
        }

        // GPS data
        hydroman::interface::DataToHydroMAN gps_data_;
        gps_data_.set_time(MOOSTime());
        if (gps_locked)
        {
            gps_data_.mutable_gps_data()->set_lat(last_nav_.global_fix().lat());
            gps_data_.mutable_gps_data()->set_lon(last_nav_.global_fix().lon());
            // This is a fake number since BF doesnt give us sat info. But is required for HydroMAN.
            gps_data_.mutable_gps_data()->set_sat(8);
            gps_data_.mutable_gps_data()->set_fix(true);
        }
        else
        {
            gps_data_.mutable_gps_data()->set_fix(false);
        }
        if (client_->connected() && gps_data_.has_gps_data())
        {
            client_->write(gps_data_);
        }

        // Depth data
        hydroman::interface::DataToHydroMAN depth_data_;
        depth_data_.set_time(MOOSTime());
        depth_data_.mutable_depth_data()->set_depth(last_nav_.global_fix().depth());
        depth_data_.mutable_depth_data()->set_stdev_depth(0.2);
        if (client_->connected() && depth_data_.has_depth_data())
        {
            client_->write(depth_data_);
        }

        // Altitude data
        hydroman::interface::DataToHydroMAN altitude_data_;
        altitude_data_.set_time(MOOSTime());
        altitude_data_.mutable_altitude_data()->set_altitude(last_nav_.global_fix().altitude());
        m_altitude = last_nav_.global_fix()
                         .altitude(); // TO DO : This is temp. We need to loop this through HM
        if (client_->connected() && altitude_data_.has_altitude_data())
        {
            client_->write(altitude_data_);
        }

        // publish a node report of IFS data in oder to display in PMV
        NodeRecord node_report("vehicle_gt", "AUV");
        node_report.setTimeStamp(MOOSTime());
        node_report.setX(last_nav_.local_fix().x());
        node_report.setY(last_nav_.local_fix().y());
        node_report.setLat(last_nav_.global_fix().lat());
        node_report.setLon(last_nav_.global_fix().lon());
        node_report.setDepth(last_nav_.global_fix().depth());
        node_report.setSpeed(last_nav_.speed().over_ground());
        node_report.setHeading(last_nav_.pose().heading());
        Notify("NODE_REPORT_LOCAL", node_report.getSpec());

        // For nav_stub
        Notify("HYDROMAN_IFS_X", last_nav_.local_fix().x());
        Notify("HYDROMAN_IFS_Y", last_nav_.local_fix().y());
    }

    if (data.HasExtension(goby::middleware::frontseat::protobuf::bluefin_data))
    {
        const auto& bluefin_data =
            data.GetExtension(goby::middleware::frontseat::protobuf::bluefin_data);
        if (bluefin_data.has_thruster())
        {
            const auto& rpm_data = bluefin_data.thruster();
            // Actuator data
            if (!m_is_hydroman3)
            {
                hydroman::interface::DataToHydroMAN actuator_data_;
                actuator_data_.set_time(MOOSTime());
                actuator_data_.mutable_actuator_data()->set_prop_rpm(rpm_data.rotation());
                std::cout << "RPM =  " << rpm_data.rotation() << " \n";
                if (client_->connected() && actuator_data_.has_actuator_data())
                {
                    client_->write(actuator_data_);
                }
            }
            else
            {
                // HydroMAN3 actuator data
                if (m_vehicle_type == "bluefin")
                {
                    hydroman::interface::DataToHydroMAN to_hm_act_;
                    to_hm_act_.set_time(MOOSTime());
                    hydroman::interface::ACTUATOR2* actuator_ =
                        to_hm_act_.mutable_actuator_data2()->add_actuator2();
                    actuator_->set_actuator_id(m_act_id_prop);
                    actuator_->set_value(rpm_data.rotation());
                    actuator_->set_actuator_name("bluefin_prop");

                    if (client_->connected() && to_hm_act_.has_actuator_data2())
                    {
                        client_->write(to_hm_act_);
                    }
                }
            }
        }
    }
}

//---------------------------------------------------------
// Handle IFS_RAW_IN
void HydroMAN_LAMSS::handle_ifs_raw(const CMOOSMsg& msg)
{
    try
    {
        // Extracting the NMEA sentence
        goby::middleware::frontseat::protobuf::Raw ifs_raw;
        parse_for_moos(msg.GetString(), &ifs_raw);
        std::string nmea_msg = ifs_raw.raw();
        NMEASentence nmea(nmea_msg, NMEASentence::VALIDATE);
        // Parsing $BFNVG message
        if (nmea.sentence_id() == "NVG")
        {
            enum
            {
                TIMESTAMP = 1,
                LATITUDE = 2,
                LAT_HEMISPHERE = 3,
                LONGITUDE = 4,
                LON_HEMISPHERE = 5,
                QUALITY_OF_POSITION = 6,
                ALTITUDE = 7,
                DEPTH = 8,
                HEADING = 9,
                ROLL = 10,
                PITCH = 11,
                COMPUTED_TIMESTAMP = 12
            };
            int quality_of_position = nmea.as<int>(QUALITY_OF_POSITION);
            if (quality_of_position == 1)
            {
                gps_locked = true;
                std::cout << "GPS lock available \n";
            }
            else
            {
                gps_locked = false;
                std::cout << "No GPS lock \n";
            }
        }

        if (nmea.sentence_id() == "DVL")
        {
            enum
            {
                TIMESTAMP = 1,
                X_VEL = 2,
                Y_VEL = 3,
                Z_VEL = 4,
                R1 = 5,
                R2 = 6,
                R3 = 7,
                R4 = 8,
                TEMPERATURE = 9,
                DVL_TIMESTAMP = 10
            };
            hydroman::interface::DataToHydroMAN to_hm_dvl_data_;
            to_hm_dvl_data_.set_time(MOOSTime());
            if (!std::isnan(nmea.as<double>(X_VEL)) && !std::isnan(nmea.as<double>(Y_VEL)) &&
                !std::isnan(nmea.as<double>(Z_VEL)))
            {
                to_hm_dvl_data_.mutable_dvl_data()->set_vel_u(nmea.as<double>(X_VEL));
                to_hm_dvl_data_.mutable_dvl_data()->set_vel_v(nmea.as<double>(Y_VEL));
                to_hm_dvl_data_.mutable_dvl_data()->set_vel_w(nmea.as<double>(Z_VEL));
            }
            if (!std::isnan(nmea.as<double>(R1)) && !std::isnan(nmea.as<double>(R2)) &&
                !std::isnan(nmea.as<double>(R3)) && !std::isnan(nmea.as<double>(R4)))
            {
                to_hm_dvl_data_.mutable_dvl_data()->set_r1(nmea.as<double>(R1));
                to_hm_dvl_data_.mutable_dvl_data()->set_r2(nmea.as<double>(R2));
                to_hm_dvl_data_.mutable_dvl_data()->set_r3(nmea.as<double>(R3));
                to_hm_dvl_data_.mutable_dvl_data()->set_r4(nmea.as<double>(R4));
            }
            if (client_->connected() && to_hm_dvl_data_.has_dvl_data())
            {
                client_->write(to_hm_dvl_data_);
            }
        }
    }
    catch (std::exception& e)
    {
        cout << "Cannot parse IFS_RAW_IN message: " << ", " << e.what() << std::endl;
    }
}

//---------------------------------------------------------
// Handle HYDROMAN_ICEX_TRACK_UPDATE
void HydroMAN_LAMSS::handle_icex_vehicle_tracking_msg(const CMOOSMsg& msg)
{
    try
    {
        lamss::hydroman::protobuf::HydromanInternal data_;
        parse_for_moos(msg.GetString(), &data_);

        if (data_.has_track_update())
        {
            lamss::hydroman::protobuf::TrackUpdate track_upt_;
            track_upt_ = data_.track_update();

            hydroman::interface::DataToHydroMAN to_hm_track_data_;
            to_hm_track_data_.set_time(track_upt_.time());
            if (track_upt_.has_vehicle_x() && track_upt_.has_vehicle_y())
            {
                if (std::isnan(track_upt_.vehicle_x()) == false &&
                    std::isnan(track_upt_.vehicle_y()) == false)
                {
                    double veh_lat{0}, veh_lon{0};
                    m_Geodesy.UTM2LatLong(track_upt_.vehicle_x(), track_upt_.vehicle_y(), veh_lat,
                                          veh_lon);
                    to_hm_track_data_.mutable_track_data()->set_lat(veh_lat);
                    to_hm_track_data_.mutable_track_data()->set_lon(veh_lon);
                }
            }
            if (track_upt_.has_vehicle_x_stdev() && track_upt_.has_vehicle_y_stdev() &&
                track_upt_.has_vehicle_corr_xy())
            {
                if (std::isnan(track_upt_.vehicle_x_stdev()) == false &&
                    std::isnan(track_upt_.vehicle_y_stdev()) == false &&
                    std::isnan(track_upt_.vehicle_corr_xy()) == false)
                {
                    // Convert correlation coefficient to covariance
                    double corr_coe = track_upt_.vehicle_corr_xy();
                    Matrix Corr;
                    Corr.ReSize(2, 2);
                    Corr(1, 1) = 1.0;
                    Corr(2, 2) = 1.0;
                    Corr(1, 2) = track_upt_.vehicle_corr_xy();
                    Corr(2, 1) = track_upt_.vehicle_corr_xy();
                    Matrix stdev;
                    stdev.ReSize(2, 2);
                    stdev = 0.0;
                    stdev(1, 1) = track_upt_.vehicle_x_stdev();
                    stdev(2, 2) = track_upt_.vehicle_y_stdev();
                    Matrix Cov;
                    Cov.ReSize(2, 2);
                    Cov = 0.0;
                    Cov = stdev * Corr * stdev;
                    double x_stdev = sqrt(Cov(1, 1));
                    double y_stdev = sqrt(Cov(2, 2));
                    double xy_cov = Cov(1, 2);
                    if (!std::isnan(xy_cov))
                    {
                        to_hm_track_data_.mutable_track_data()->set_stdev_x(
                            track_upt_.vehicle_x_stdev());
                        to_hm_track_data_.mutable_track_data()->set_stdev_y(
                            track_upt_.vehicle_y_stdev());
                        to_hm_track_data_.mutable_track_data()->set_cov_xy(
                            abs(xy_cov)); // Inserting abs value
                                          // is just for extra safety.
                    }
                }
            }
            if (client_->connected() && to_hm_track_data_.has_track_data())
            {
                client_->write(to_hm_track_data_);
            }
        }
    }
    catch (std::exception& e)
    {
        cout << "Cannot parse HYDROMAN_ICEX_TRACK_UPDATE message: " << ", " << e.what()
             << std::endl;
    }
}

//---------------------------------------------------------
// Handle HYDROMAN_ICEX_TRACK_UPDATE
void HydroMAN_LAMSS::handle_utm_update(const CMOOSMsg& msg)
{
    // First, let's re-initialize the geodessy of this app
    m_Geodesy.Initialise(m_lat_origin, m_lon_origin);

    // Now let's send the new utm datum info to the HydroMAN side, so that they can update too.
    utm_datum_update_cnt += 1;
    hydroman::interface::DataToHydroMAN to_hm_utm_datum_;
    to_hm_utm_datum_.set_time(MOOSTime());
    to_hm_utm_datum_.mutable_utm_datum_data()->set_origin_lat(m_lat_origin);
    to_hm_utm_datum_.mutable_utm_datum_data()->set_origin_lon(m_lon_origin);
    to_hm_utm_datum_.mutable_utm_datum_data()->set_switch_count(utm_datum_update_cnt);
    if (client_->connected() && to_hm_utm_datum_.has_utm_datum_data())
    {
        client_->write(to_hm_utm_datum_);
    }
}

//---------------------------------------------------------
// Handle glider mode active/inactive
void HydroMAN_LAMSS::handle_glider_mode(bool is_glider_mode)
{
    hydroman::interface::DataToHydroMAN to_hm_veh_mode_;
    to_hm_veh_mode_.set_time(MOOSTime());

    if (is_glider_mode)
    {
        to_hm_veh_mode_.mutable_vehicle_mode()->set_mode_id(m_glider_mode_id);
        to_hm_veh_mode_.mutable_vehicle_mode()->set_mode_name("glider");
    }
    else
    {
        to_hm_veh_mode_.mutable_vehicle_mode()->set_mode_id(m_prop_mode_id);
        to_hm_veh_mode_.mutable_vehicle_mode()->set_mode_name("propelled");
    }
    if (client_->connected() && to_hm_veh_mode_.has_vehicle_mode())
    {
        client_->write(to_hm_veh_mode_);
    }
}

//---------------------------------------------------------
// Handle ACTUATOR_DATA data
void HydroMAN_LAMSS::handle_actuator_data(double rcvd_time,
                                          const lamss::hybrid_uuv::protobuf::ACTUATOR_DATA& act_)
{
    hydroman::interface::DataToHydroMAN to_hm_act_;
    to_hm_act_.set_time(MOOSTime());

    for (int j = 0; j < act_.actuator2_size(); j++)
    { // Iterating through the actuators in the MOOS msg
        hydroman::interface::ACTUATOR2* actuator_;

        if (m_vehicle_type == "xl_hybrid")
        {
            if (act_.actuator2(j).actuator_id() == m_act_id_port_thrust)
            {
                // Port thruster
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_port_thrust);
                actuator_->set_value(act_.actuator2(j).rpm());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_stbd_thrust)
            {
                // STBD thruster
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_stbd_thrust);
                actuator_->set_value(act_.actuator2(j).rpm());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_top_rud)
            {
                // Upper rudder
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_top_rud);
                actuator_->set_value(act_.actuator2(j).angle());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_btm_rud)
            {
                // Lower rudder
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_btm_rud);
                actuator_->set_value(act_.actuator2(j).angle());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_port_canard)
            {
                // Port canard
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_port_canard);
                actuator_->set_value(act_.actuator2(j).angle());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_stbd_canard)
            {
                // STBD canard
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_stbd_canard);
                actuator_->set_value(act_.actuator2(j).angle());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_fwdport_tt)
            {
                // Fwd port trim tank
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_fwdport_tt);
                actuator_->set_value(act_.actuator2(j).mass());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_fwdstbd_tt)
            {
                // Fwd stbd trim tank
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_fwdstbd_tt);
                actuator_->set_value(act_.actuator2(j).mass());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_aftport_tt)
            {
                // Aft port trim tank
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_aftport_tt);
                actuator_->set_value(act_.actuator2(j).mass());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_aftstbd_tt)
            {
                // Aft stbd trim tank
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_aftstbd_tt);
                actuator_->set_value(act_.actuator2(j).mass());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
        }

        if (m_vehicle_type == "micro_hybrid")
        {
            if (act_.actuator2(j).actuator_id() == m_act_id_prop)
            {
                // Main prop
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_prop);
                actuator_->set_value(act_.actuator2(j).rpm());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_btm_rud)
            {
                // Lower rudder
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_btm_rud);
                actuator_->set_value(act_.actuator2(j).angle());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_top_rud)
            {
                // Upper rudder
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_top_rud);
                actuator_->set_value(act_.actuator2(j).angle());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_port_elv)
            {
                // Port elev
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_port_elv);
                actuator_->set_value(act_.actuator2(j).angle());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_stbd_elv)
            {
                // STBD elev
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_stbd_elv);
                actuator_->set_value(act_.actuator2(j).angle());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_fwd_tt)
            {
                // Fwd trim tank
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_fwd_tt);
                actuator_->set_value(act_.actuator2(j).mass());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
            if (act_.actuator2(j).actuator_id() == m_act_id_aft_tt)
            {
                // Aft trim tank
                actuator_ = to_hm_act_.mutable_actuator_data2()->add_actuator2();
                actuator_->set_actuator_id(m_act_id_aft_tt);
                actuator_->set_value(act_.actuator2(j).mass());
                actuator_->set_actuator_name(act_.actuator2(j).actuator_name());
            }
        }
    } // end - iterating through the actuators in the MOOS msg

    if (client_->connected() && to_hm_act_.has_actuator_data2())
    {
        client_->write(to_hm_act_);
    }
}
