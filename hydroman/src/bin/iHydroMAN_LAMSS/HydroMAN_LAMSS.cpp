// Copyright 2021-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include "HydroMAN_LAMSS.h"

#include <cmath>
#include <iostream>

#include "MBUtils.h"
#include "NodeRecord.h"
#include "goby/middleware/frontseat/bluefin/bluefin.pb.h"
#include "goby/middleware/protobuf/frontseat.pb.h"
#include "goby/util/linebasedcomms/nmea_sentence.h"
#include "lamss/autonomy/hybrid_uuv_frontseat.pb.h"
#include "lamss/hydroman/internal.pb.h"

using goby::util::NMEASentence;

bool HydroMAN_LAMSS::OnNewMail(MOOSMSG_LIST& NewMail)
{
    bool new_origin = false;
    for (auto& msg : NewMail)
    {
        const std::string key = msg.GetKey();
        if (key == "IFS_DATA_IN")
            handle_ifs_data(msg);
        else if (key == "IFS_RAW_IN")
            handle_ifs_raw(msg);
        else if (key == "HYDROMAN_ICEX_TRACK_UPDATE")
            handle_track_update(msg);
        else if (key == "VEHICLE_NAME")
            m_vehicle_name = msg.GetString();
        else if (key == "GLIDER_MODE")
            handle_glider_mode(MOOSToUpper(msg.GetString()) == "ACTIVE");
        else if (key == "ACTUATOR_DATA")
            handle_actuator_data(msg);
        else if (key == "LAT_ORIGIN" || key == "LONG_ORIGIN")
        {
            double& origin = key == "LAT_ORIGIN" ? m_lat_origin : m_lon_origin;
            const double value = msg.GetDouble();
            // HydroMAN starts on the mission's origin, and pHM_SensorFusion aborts on a datum
            // update that arrives before its EKF is initialised, so only a change is sent
            if (!std::isnan(value) && std::abs(value - origin) > 1e-6)
            {
                origin = value;
                new_origin = true;
            }
        }
    }
    if (new_origin)
        handle_utm_update();
    return true;
}

bool HydroMAN_LAMSS::OnConnectToServer()
{
    RegisterVariables();
    return true;
}

bool HydroMAN_LAMSS::Iterate()
{
    if (!client_->connected())
    {
        std::cout << "Disconnected from the HydroMAN gateway; reconnecting" << std::endl;
        client_->connect(m_hm_gateway_ip_str, m_hm_gateway_port);
    }
    try
    {
        io_.poll();
    }
    catch (boost::system::error_code& ec)
    {
        std::cout << "Cannot reach the HydroMAN gateway: " << ec << std::endl;
    }
    return true;
}

bool HydroMAN_LAMSS::OnStartUp()
{
    std::string sVal;
    if (m_MissionReader.GetConfigurationParam("actuator_id_main_propeller", sVal) &&
        !setIntOnString(m_act_id_prop, sVal))
    {
        std::cout << "actuator_id_main_propeller is not an integer: " << sVal << std::endl;
        return false;
    }

    if (m_MissionReader.GetConfigurationParam("hybrid_actuators", sVal) && !parse_actuators(sVal))
        return false;
    if (m_MissionReader.GetConfigurationParam("propelled_mode_id", sVal) &&
        !setIntOnString(m_prop_mode_id, sVal))
    {
        std::cout << "propelled_mode_id is not an integer: " << sVal << std::endl;
        return false;
    }
    if (m_MissionReader.GetConfigurationParam("glider_mode_id", sVal) &&
        !setIntOnString(m_glider_mode_id, sVal))
    {
        std::cout << "glider_mode_id is not an integer: " << sVal << std::endl;
        return false;
    }
    m_mode_id = m_prop_mode_id;

    if (!m_MissionReader.GetConfigurationParam("hydroman_gateway_port", sVal))
    {
        std::cout << "hydroman_gateway_port is not set" << std::endl;
        return false;
    }
    m_hm_gateway_port = atoi(sVal.c_str());

    if (m_MissionReader.GetConfigurationParam("hydroman_gateway_ip", sVal))
    {
        boost::system::error_code ec;
        boost::asio::ip::address::from_string(sVal, ec);
        if (ec)
        {
            std::cout << "hydroman_gateway_ip is not an IP address: " << ec.message() << std::endl;
            return false;
        }
        m_hm_gateway_ip_str = sVal;
    }

    connectToiHydroMAN_Gateway();
    client_->read_callback<hydroman::interface::DataFromHydroMAN>(
        [this](const hydroman::interface::DataFromHydroMAN& msg,
               const boost::asio::ip::tcp::endpoint& ep)
        { handle_DataFromHydroMAN_interfaceMsges(msg, ep); });

    if (!m_MissionReader.GetValue("LatOrigin", m_lat_origin) ||
        !m_MissionReader.GetValue("LongOrigin", m_lon_origin))
    {
        std::cout << "LatOrigin and LongOrigin must be set in the mission file" << std::endl;
        return false;
    }
    if (!m_Geodesy.Initialise(m_lat_origin, m_lon_origin))
    {
        std::cout << "Cannot initialise the geodesy" << std::endl;
        return false;
    }

    RegisterVariables();
    return true;
}

void HydroMAN_LAMSS::RegisterVariables()
{
    Register("LAT_ORIGIN", 0);
    Register("LONG_ORIGIN", 0);
    Register("IFS_DATA_IN", 0);
    Register("IFS_RAW_IN", 0);
    Register("HYDROMAN_ICEX_TRACK_UPDATE", 0);
    Register("VEHICLE_NAME", 0);
    if (!m_hybrid_actuators.empty())
    {
        Register("GLIDER_MODE", 0);
        Register("ACTUATOR_DATA", 0);
    }
}

void HydroMAN_LAMSS::connectToiHydroMAN_Gateway()
{
    std::cout << "Connecting to the HydroMAN gateway at " << m_hm_gateway_ip_str << ":"
              << m_hm_gateway_port << std::endl;
    bool reported = false;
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
            if (!reported)
                std::cout << "Waiting for the HydroMAN gateway: " << ec << std::endl;
            reported = true;
        }
    }
    std::cout << "Connected to the HydroMAN gateway" << std::endl;
}

void HydroMAN_LAMSS::handle_DataFromHydroMAN_interfaceMsges(
    const hydroman::interface::DataFromHydroMAN& msg, const boost::asio::ip::tcp::endpoint&)
{
    Notify("I_HYDROMAN_RAW_IN", msg.ShortDebugString());

    if (msg.has_nav())
    {
        const auto& nav = msg.nav();
        if (!std::isnan(nav.lat()) && !std::isnan(nav.lon()) && !std::isnan(nav.depth()) &&
            !std::isnan(nav.vel_u()) && !std::isnan(nav.roll()) && !std::isnan(nav.pitch()) &&
            !std::isnan(nav.heading()))
        {
            double veh_x{0}, veh_y{0};
            m_Geodesy.LatLong2LocalUTM(nav.lat(), nav.lon(), veh_y, veh_x);
            if (!std::isnan(veh_x) && !std::isnan(veh_y))
            {
                using goby::middleware::frontseat::protobuf::Source;
                goby::middleware::frontseat::protobuf::NodeStatus solution;
                solution.set_time(msg.time());
                solution.set_name(m_vehicle_name);
                solution.mutable_local_fix()->set_x(veh_x);
                solution.mutable_local_fix()->set_y(veh_y);
                solution.mutable_local_fix()->set_z(-nav.depth());
                solution.mutable_global_fix()->set_lat(nav.lat());
                solution.mutable_global_fix()->set_lon(nav.lon());
                solution.mutable_global_fix()->set_depth(nav.depth());
                solution.mutable_global_fix()->set_altitude(m_altitude);
                solution.mutable_speed()->set_over_ground(nav.vel_u());
                solution.mutable_pose()->set_heading(nav.heading());
                solution.mutable_pose()->set_pitch(nav.pitch());
                solution.mutable_pose()->set_roll(nav.roll());
                if (nav.has_pos_source())
                    solution.mutable_source()->set_position(
                        nav.pos_source() == hydroman::interface::NAV::GPS
                            ? Source::GPS
                            : Source::INERTIAL_NAVIGATION_SYSTEM);

                std::string serialized;
                serialize_for_moos(&serialized, solution);
                Notify("HYDROMAN_NAV_DATA", serialized);

                NodeRecord node_report(m_vehicle_name + "_HM", "AUV");
                node_report.setTimeStamp(msg.time());
                node_report.setX(veh_x);
                node_report.setY(veh_y);
                node_report.setLat(nav.lat());
                node_report.setLon(nav.lon());
                node_report.setDepth(nav.depth());
                node_report.setSpeed(nav.vel_u());
                node_report.setHeading(nav.heading());
                Notify("NODE_REPORT_LOCAL", node_report.getSpec());
            }
        }
    }

    if (msg.has_moos_publish() && msg.moos_publish().has_msg_name())
    {
        const auto& publish = msg.moos_publish();
        if (publish.has_msg_string())
            Notify(publish.msg_name(), publish.msg_string());
        else if (publish.has_msg_double())
            Notify(publish.msg_name(), publish.msg_double());
    }
}

void HydroMAN_LAMSS::handle_ifs_data(const CMOOSMsg& msg)
{
    goby::middleware::frontseat::protobuf::InterfaceData data;
    parse_for_moos(msg.GetString(), &data);

    if (data.has_node_status())
    {
        const auto& nav = data.node_status();

        hydroman::interface::DataToHydroMAN imu;
        imu.set_time(MOOSTime());
        imu.mutable_imu_data()->set_roll(nav.pose().roll());
        imu.mutable_imu_data()->set_pitch(nav.pose().pitch());
        imu.mutable_imu_data()->set_heading(nav.pose().heading());
        write(imu);

        hydroman::interface::DataToHydroMAN gps;
        gps.set_time(MOOSTime());
        gps.mutable_gps_data()->set_fix(gps_locked);
        if (gps_locked)
        {
            gps.mutable_gps_data()->set_lat(nav.global_fix().lat());
            gps.mutable_gps_data()->set_lon(nav.global_fix().lon());
            // HydroMAN requires a satellite count, which the Bluefin frontseat does not give
            gps.mutable_gps_data()->set_sat(8);
        }
        write(gps);

        hydroman::interface::DataToHydroMAN depth;
        depth.set_time(MOOSTime());
        depth.mutable_depth_data()->set_depth(nav.global_fix().depth());
        depth.mutable_depth_data()->set_stdev_depth(0.2);
        write(depth);

        hydroman::interface::DataToHydroMAN altitude;
        altitude.set_time(MOOSTime());
        altitude.mutable_altitude_data()->set_altitude(nav.global_fix().altitude());
        m_altitude = nav.global_fix().altitude();
        write(altitude);

        NodeRecord node_report("vehicle_gt", "AUV");
        node_report.setTimeStamp(MOOSTime());
        node_report.setX(nav.local_fix().x());
        node_report.setY(nav.local_fix().y());
        node_report.setLat(nav.global_fix().lat());
        node_report.setLon(nav.global_fix().lon());
        node_report.setDepth(nav.global_fix().depth());
        node_report.setSpeed(nav.speed().over_ground());
        node_report.setHeading(nav.pose().heading());
        Notify("NODE_REPORT_LOCAL", node_report.getSpec());

        // the frontseat's position, as truth for simulated track updates
        Notify("HYDROMAN_IFS_X", nav.local_fix().x());
        Notify("HYDROMAN_IFS_Y", nav.local_fix().y());
    }

    if (data.HasExtension(goby::middleware::frontseat::protobuf::bluefin_data))
    {
        const auto& bluefin =
            data.GetExtension(goby::middleware::frontseat::protobuf::bluefin_data);
        if (bluefin.has_thruster())
        {
            hydroman::interface::DataToHydroMAN actuators;
            actuators.set_time(MOOSTime());
            auto* prop = actuators.mutable_actuator_data2()->add_actuator2();
            prop->set_actuator_id(m_act_id_prop);
            prop->set_value(bluefin.thruster().rotation());
            prop->set_actuator_name("bluefin_prop");
            write(actuators);
        }
    }
}

void HydroMAN_LAMSS::handle_ifs_raw(const CMOOSMsg& msg)
{
    try
    {
        goby::middleware::frontseat::protobuf::Raw ifs_raw;
        parse_for_moos(msg.GetString(), &ifs_raw);
        NMEASentence nmea(ifs_raw.raw(), NMEASentence::VALIDATE);
        if (nmea.sentence_id() == "NVG")
        {
            enum
            {
                QUALITY_OF_POSITION = 6
            };
            gps_locked = nmea.as<int>(QUALITY_OF_POSITION) == 1;
        }
        else if (nmea.sentence_id() == "DVL")
        {
            enum
            {
                X_VEL = 2,
                Y_VEL = 3,
                Z_VEL = 4,
                R1 = 5,
                R2 = 6,
                R3 = 7,
                R4 = 8
            };
            hydroman::interface::DataToHydroMAN dvl;
            dvl.set_time(MOOSTime());
            if (!std::isnan(nmea.as<double>(X_VEL)) && !std::isnan(nmea.as<double>(Y_VEL)) &&
                !std::isnan(nmea.as<double>(Z_VEL)))
            {
                dvl.mutable_dvl_data()->set_vel_u(nmea.as<double>(X_VEL));
                dvl.mutable_dvl_data()->set_vel_v(nmea.as<double>(Y_VEL));
                dvl.mutable_dvl_data()->set_vel_w(nmea.as<double>(Z_VEL));
            }
            if (!std::isnan(nmea.as<double>(R1)) && !std::isnan(nmea.as<double>(R2)) &&
                !std::isnan(nmea.as<double>(R3)) && !std::isnan(nmea.as<double>(R4)))
            {
                dvl.mutable_dvl_data()->set_r1(nmea.as<double>(R1));
                dvl.mutable_dvl_data()->set_r2(nmea.as<double>(R2));
                dvl.mutable_dvl_data()->set_r3(nmea.as<double>(R3));
                dvl.mutable_dvl_data()->set_r4(nmea.as<double>(R4));
            }
            if (dvl.has_dvl_data())
                write(dvl);
        }
    }
    catch (std::exception& e)
    {
        std::cout << "Cannot parse IFS_RAW_IN: " << e.what() << std::endl;
    }
}

void HydroMAN_LAMSS::handle_track_update(const CMOOSMsg& msg)
{
    lamss::hydroman::HydromanInternal internal;
    parse_for_moos(msg.GetString(), &internal);
    if (!internal.has_track_update())
        return;
    const auto& track = internal.track_update();

    hydroman::interface::DataToHydroMAN fix;
    fix.set_time(track.time());
    if (track.has_vehicle_x() && track.has_vehicle_y() && !std::isnan(track.vehicle_x()) &&
        !std::isnan(track.vehicle_y()))
    {
        double lat{0}, lon{0};
        m_Geodesy.UTM2LatLong(track.vehicle_x(), track.vehicle_y(), lat, lon);
        fix.mutable_track_data()->set_lat(lat);
        fix.mutable_track_data()->set_lon(lon);
    }
    if (track.has_vehicle_x_stdev() && track.has_vehicle_y_stdev() && track.has_vehicle_corr_xy())
    {
        const double cov_xy =
            track.vehicle_x_stdev() * track.vehicle_y_stdev() * track.vehicle_corr_xy();
        if (!std::isnan(cov_xy))
        {
            fix.mutable_track_data()->set_stdev_x(track.vehicle_x_stdev());
            fix.mutable_track_data()->set_stdev_y(track.vehicle_y_stdev());
            fix.mutable_track_data()->set_cov_xy(std::abs(cov_xy));
        }
    }
    if (fix.has_track_data())
        write(fix);
}

void HydroMAN_LAMSS::handle_utm_update()
{
    m_Geodesy.Initialise(m_lat_origin, m_lon_origin);

    hydroman::interface::DataToHydroMAN datum;
    datum.set_time(MOOSTime());
    datum.mutable_utm_datum_data()->set_origin_lat(m_lat_origin);
    datum.mutable_utm_datum_data()->set_origin_lon(m_lon_origin);
    datum.mutable_utm_datum_data()->set_switch_count(++utm_datum_update_cnt);
    write(datum);
}

bool HydroMAN_LAMSS::parse_actuators(const std::string& spec)
{
    for (const auto& entry : parseString(spec, ','))
    {
        auto fields = parseString(entry, ':');
        HybridActuator actuator;
        int actuator_id = 0;
        bool ok =
            (fields.size() == 2 || fields.size() == 3) &&
            setIntOnString(actuator_id, stripBlankEnds(fields[0])) &&
            (fields.size() == 2 || setIntOnString(actuator.mode_id, stripBlankEnds(fields[2])));
        std::string kind = ok ? MOOSToLower(stripBlankEnds(fields[1])) : "";
        if (kind == "rpm")
            actuator.value = ActuatorValue::RPM;
        else if (kind == "angle")
            actuator.value = ActuatorValue::ANGLE;
        else if (kind == "mass")
            actuator.value = ActuatorValue::MASS;
        else
        {
            std::cout << "hybrid_actuators: expected <id>:<rpm|angle|mass>[:<mode id>], not "
                      << entry << std::endl;
            return false;
        }
        m_hybrid_actuators[actuator_id] = actuator;
    }
    return true;
}

void HydroMAN_LAMSS::handle_glider_mode(bool gliding)
{
    m_mode_id = gliding ? m_glider_mode_id : m_prop_mode_id;
    hydroman::interface::DataToHydroMAN mode;
    mode.set_time(MOOSTime());
    mode.mutable_vehicle_mode()->set_mode_id(m_mode_id);
    mode.mutable_vehicle_mode()->set_mode_name(gliding ? "glider" : "propelled");
    write(mode);
}

void HydroMAN_LAMSS::handle_actuator_data(const CMOOSMsg& msg)
{
    lamss::autonomy::hybrid_uuv::Sim sim;
    parse_for_moos(msg.GetString(), &sim);

    hydroman::interface::DataToHydroMAN actuators;
    actuators.set_time(MOOSTime());
    for (const auto& actuator : sim.act_data().actuator2())
    {
        auto it = m_hybrid_actuators.find(actuator.actuator_id());
        if (it == m_hybrid_actuators.end() ||
            (it->second.mode_id >= 0 && it->second.mode_id != m_mode_id))
            continue;
        auto* to_hm = actuators.mutable_actuator_data2()->add_actuator2();
        to_hm->set_actuator_id(actuator.actuator_id());
        to_hm->set_actuator_name(actuator.actuator_name());
        switch (it->second.value)
        {
            case ActuatorValue::RPM: to_hm->set_value(actuator.rpm()); break;
            case ActuatorValue::ANGLE: to_hm->set_value(actuator.angle()); break;
            case ActuatorValue::MASS: to_hm->set_value(actuator.mass()); break;
        }
    }
    if (actuators.has_actuator_data2())
        write(actuators);
}
