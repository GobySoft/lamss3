// Copyright 2023-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

// #include "goby/middleware/frontseat/bluefin/bluefin.pb.h" // don't bring in Bluefin stuff
#include "goby/moos/goby_moos_app.h"
#include "goby/moos/moos_geodesy.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "goby/time/convert.h"
#include <MOOS/libMOOS/Utils/MOOSUtilityFunctions.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <goby/middleware/protobuf/frontseat.pb.h>
#include <goby/middleware/protobuf/frontseat_data.pb.h>
#include <iomanip>
#include <sstream>
#include <sys/time.h>
#include <unordered_map>

#include "iLamssFrontSeat_config.pb.h"

using goby::glog;
using lamss::autonomy::iLamssFrontSeatConfig;

const double last_pose_time_not_present = -1;

class iLamssFrontSeat : public goby::moos::GobyMOOSApp
{
  public:
    static iLamssFrontSeat* get_instance();

  private:
    iLamssFrontSeat(iLamssFrontSeatConfig& cfg);
    ~iLamssFrontSeat() {}

    void loop() override; // from GobyMOOSApp

    void handle_origin(const CMOOSMsg& msg);
    void handle_frontseat(const CMOOSMsg& msg);
    void handle_dvl(const CMOOSMsg& msg);
    void handle_rpm(const CMOOSMsg& msg);
    void handle_gps_update(const CMOOSMsg& msg);

    std::string SecondsSinceMidnight(int nDigits);
    std::string gen_NMEAchecksum(const char* str);
    void send_raw_nmea(std::string nmea, std::string desc);

  private:
    static iLamssFrontSeatConfig cfg_;
    static iLamssFrontSeat* inst_;

    bool new_fs_data_;

    std::unordered_map<std::string, double> origin_;
    std::unordered_map<std::string, double> frontseat_;
    std::unordered_map<std::string, double> dvl_data_;

    goby::moos::CMOOSGeodesy geodesy_;

    goby::middleware::frontseat::protobuf::EulerAngles last_pose_;
    double last_pose_time_;

    double gps_received_at_;
};

int main(int argc, char* argv[])
{
    // Invoke Goby's main loop to call our code
    return goby::moos::run<iLamssFrontSeat>(argc, argv);
}

iLamssFrontSeatConfig iLamssFrontSeat::cfg_;
iLamssFrontSeat* iLamssFrontSeat::inst_ = nullptr;

iLamssFrontSeat* iLamssFrontSeat::get_instance()
{
    if (!inst_)
        inst_ = new iLamssFrontSeat(cfg_);

    return inst_;
}

iLamssFrontSeat::iLamssFrontSeat(iLamssFrontSeatConfig& cfg)
    : goby::moos::GobyMOOSApp(&cfg),
      new_fs_data_(false),
      last_pose_time_(last_pose_time_not_present),
      gps_received_at_(0.0)
{
    // UTM Origin (from pFrontSeatData)
    subscribe("LAT_ORIGIN", &iLamssFrontSeat::handle_origin, this);
    subscribe("LONG_ORIGIN", &iLamssFrontSeat::handle_origin, this);
    geodesy_.Initialise(cfg_.common().lat_origin(), cfg_.common().lon_origin());

    // Vehicle position, attitude, speed (from the vehicle model)
    subscribe("FRONTSEAT_LATITUDE", &iLamssFrontSeat::handle_frontseat, this);
    subscribe("FRONTSEAT_LONGITUDE", &iLamssFrontSeat::handle_frontseat, this);
    subscribe("FRONTSEAT_DEPTH", &iLamssFrontSeat::handle_frontseat, this);
    subscribe("FRONTSEAT_YAW", &iLamssFrontSeat::handle_frontseat, this);
    subscribe("FRONTSEAT_PITCH", &iLamssFrontSeat::handle_frontseat, this);
    subscribe("FRONTSEAT_ROLL", &iLamssFrontSeat::handle_frontseat, this);
    subscribe("FRONTSEAT_SPEED", &iLamssFrontSeat::handle_frontseat, this);

    // Vehicle altitude (based on bathymetric data; from pFrontSeatData)
    subscribe("FRONTSEAT_ALTITUDE", &iLamssFrontSeat::handle_frontseat, this);

    // DVL data (from uSimDVL)
    subscribe("FRONTSEAT_DVL_U", &iLamssFrontSeat::handle_dvl, this);
    subscribe("FRONTSEAT_DVL_V", &iLamssFrontSeat::handle_dvl, this);
    subscribe("FRONTSEAT_DVL_W", &iLamssFrontSeat::handle_dvl, this);

    // Other raw data
    subscribe("FRONTSEAT_RPM", &iLamssFrontSeat::handle_rpm, this);
    subscribe("FRONTSEAT_GPS_UPDATE_RECEIVED", &iLamssFrontSeat::handle_gps_update, this);

    glog.is_verbose() && glog << "Initialization complete." << std::endl;
};

void iLamssFrontSeat::handle_origin(const CMOOSMsg& msg)
{
    origin_[msg.GetName()] = msg.GetDouble();
}

void iLamssFrontSeat::handle_frontseat(const CMOOSMsg& msg)
{
    frontseat_[msg.GetName()] = msg.GetDouble();
    new_fs_data_ = true;
}

void iLamssFrontSeat::handle_dvl(const CMOOSMsg& msg)
{
    dvl_data_[msg.GetName()] = msg.GetDouble();
}

void iLamssFrontSeat::handle_rpm(const CMOOSMsg& msg)
{
    /*** Commented out to avoid bringing in Bluefin stuff from Goby
    goby::middleware::frontseat::protobuf::InterfaceData ifs_data;
    auto& thruster_data =
        *ifs_data.MutableExtension(goby::middleware::frontseat::protobuf::bluefin_data)
             ->mutable_thruster();
    std::string serialized;
    serialize_for_moos(&serialized, ifs_data);
    publish("IFS_DATA_IN", serialized);
    */

    std::stringstream bfrvl;
    bfrvl << "$BFRVL," << SecondsSinceMidnight(3) << "," << std::fixed << std::setprecision(1)
          << msg.GetDouble() << ",*";
    bfrvl << gen_NMEAchecksum(bfrvl.str().c_str());
    send_raw_nmea(bfrvl.str(), "Raw Vehicle Speed");
}

void iLamssFrontSeat::handle_gps_update(const CMOOSMsg&) { gps_received_at_ = MOOSTime(); }

std::string iLamssFrontSeat::SecondsSinceMidnight(int nDigits)
{
    std::stringstream ss;
    struct timeval tv;
    struct timezone tz;
    struct tm today;
    std::string sVar;

    gettimeofday(&tv, &tz);
    gmtime_r(&(tv.tv_sec), &today);

    // Decimal digits allowed
    if (nDigits < 1)
        nDigits = 1;
    if (nDigits > 6)
        nDigits = 6;

    // Generate time string
    ss << std::setw(2) << std::setfill('0') << today.tm_hour;
    ss << std::setw(2) << std::setfill('0') << today.tm_min;
    ss << std::setw(2) << std::setfill('0') << today.tm_sec;
    ss << ".";
    ss << std::setw(nDigits) << std::setfill('0') << floor(tv.tv_usec * pow(10.0, nDigits - 6));
    ss >> sVar;

    return sVar;
}

std::string iLamssFrontSeat::gen_NMEAchecksum(const char* str)
{
    // This is a modified version of the VerifyChecksum() code written by
    // Andrew Patrikalakis
    // The original code can be found in <MOOSPATH>/lib/anrp_util/NMEAMessage.h

    const char *st, *ed;
    int sum = 0;

    std::stringstream ss;
    std::string check_sum;

    st = strchr(str, '$');
    ed = strchr(str, '*');

    if (!st || !ed)
    {
        return 0;
    }

    for (st++; st < ed; st++) { sum ^= *st; }

    //This part was added by Matt on RVCT during May 07
    char buf[8];
    sprintf(buf, "%02X", sum);
    return buf;
}

double asDegrees(double radians)
{
    const double pi = 3.14159;
    double degrees = radians * 180.0 / pi;
    while (degrees <= -180) degrees += 360;
    while (degrees > 180) degrees -= 360;
    return degrees;
}

std::string doubleToString(double val, int digits)
{
    char buffAUX[10] = "%.5f\0";
    if ((digits > 0) && (digits < 7))
        buffAUX[2] = digits + 48;

    char buff[100];
    sprintf(buff, buffAUX, val);

    std::string str = buff;
    return (str);
}

std::string intToString(int val)
{
    char buff[500];
    sprintf(buff, "%d", val);
    std::string str = buff;
    return (str);
}

void iLamssFrontSeat::send_raw_nmea(std::string nmea, std::string desc)
{
    std::string message = "@PB[goby.middleware.frontseat.protobuf.Raw]";
    message += " raw: \"" + nmea + "\"";
    message += " description: \"" + desc + "\"";

    publish("IFS_RAW_IN", message);
}

void iLamssFrontSeat::loop()
{
    double curr_time = MOOSTime();

    // DVL
    if (dvl_data_.size() == 3)
    {
        double u = dvl_data_["FRONTSEAT_DVL_U"];
        double v = dvl_data_["FRONTSEAT_DVL_V"];
        double w = dvl_data_["FRONTSEAT_DVL_W"];

        /*** Commented out to avoid bringing in Bluefin stuff from Goby
        goby::middleware::frontseat::protobuf::InterfaceData ifs_data;
        auto& dvl_data =
            *ifs_data.MutableExtension(goby::middleware::frontseat::protobuf::bluefin_data)
                 ->mutable_dvl();
        dvl_data.set_u(u);
        dvl_data.set_v(v);
        dvl_data.set_w(w);
        dvl_data.set_temperature(15.0); // copied from hard-coded value in the NMEA message below
        std::string serialized;
        serialize_for_moos(&serialized, ifs_data);
        publish("IFS_DATA_IN", serialized);
        */

        std::stringstream bfdvl;
        bfdvl << "$BFDVL," << SecondsSinceMidnight(3) << "," << std::fixed << std::setprecision(3)
              << u << "," << v << "," << w << ",0,0,0,0,15.0," << SecondsSinceMidnight(3) << "*";
        bfdvl << gen_NMEAchecksum(bfdvl.str().c_str());
        send_raw_nmea(bfdvl.str(), "Raw DVL Data");

        dvl_data_.clear();
    }

    // UTM Origin
    if (origin_.size() == 2)
    {
        geodesy_.Initialise(origin_["LAT_ORIGIN"], origin_["LONG_ORIGIN"]);
        glog.is_verbose() && glog << "New UTM origin lat=" << origin_["LAT_ORIGIN"]
                                  << " lon=" << origin_["LONG_ORIGIN"] << std::endl;
        origin_.clear();
    }

    // IFS_DATA_IN
    if (frontseat_.size() < 8)
    {
        glog.is_verbose() && glog << "Not enough data (" << frontseat_.size()
                                  << ") to publish IFS_DATA_IN" << std::endl;
        return;
    }
    else if (!new_fs_data_)
    {
        return;
    }
    new_fs_data_ = false;

    double latitude = frontseat_["FRONTSEAT_LATITUDE"];
    double longitude = frontseat_["FRONTSEAT_LONGITUDE"];
    double depth = frontseat_["FRONTSEAT_DEPTH"];
    double yaw_rad = frontseat_["FRONTSEAT_YAW"];
    double pitch_rad = frontseat_["FRONTSEAT_PITCH"];
    double roll_rad = frontseat_["FRONTSEAT_ROLL"];
    double speed = frontseat_["FRONTSEAT_SPEED"];
    double altitude = frontseat_["FRONTSEAT_ALTITUDE"];

    double nav_x, nav_y;
    geodesy_.LatLong2LocalUTM(latitude, longitude, nav_y, nav_x);
    double nav_z = -depth;

    bool is_gps_fix = gps_received_at_ > (curr_time - 2);

    double heading_deg = asDegrees(-yaw_rad);
    double pitch_deg = asDegrees(pitch_rad);
    double roll_deg = asDegrees(roll_rad);

    double heading_rate = 0;
    double pitch_rate = 0;
    double roll_rate = 0;

    if (last_pose_time_ != last_pose_time_not_present)
    {
        double delta_time = curr_time - last_pose_time_;
        heading_rate = (heading_deg - last_pose_.heading()) / delta_time;
        pitch_rate = (pitch_deg - last_pose_.pitch()) / delta_time;
        roll_rate = (roll_deg - last_pose_.roll()) / delta_time;
    }

    goby::middleware::frontseat::protobuf::NodeStatus data;

    data.set_time_with_units(
        goby::time::convert_from_nmea<goby::time::MicroTime>(SecondsSinceMidnight(3)));
    data.set_name(cfg_.common().community());
    data.set_type(goby::middleware::frontseat::protobuf::AUV);

    data.mutable_global_fix()->set_lat(latitude);
    data.mutable_global_fix()->set_lon(longitude);
    if (is_gps_fix)
    {
        data.mutable_source()->set_position(goby::middleware::frontseat::protobuf::Source::GPS);
    }

    data.mutable_global_fix()->set_altitude(altitude);
    data.mutable_global_fix()->set_depth(depth);

    data.mutable_speed()->set_over_ground(speed);

    data.mutable_pose()->set_heading(heading_deg);
    data.mutable_pose()->set_pitch(pitch_deg);
    data.mutable_pose()->set_roll(roll_deg);

    data.mutable_pose()->set_heading_rate(heading_rate);
    data.mutable_pose()->set_pitch_rate(pitch_rate);
    data.mutable_pose()->set_roll_rate(roll_rate);

    last_pose_.CopyFrom(data.pose());
    last_pose_time_ = curr_time;

    data.mutable_local_fix()->set_x(nav_x);
    data.mutable_local_fix()->set_y(nav_y);
    data.mutable_local_fix()->set_z(nav_z);

    goby::middleware::frontseat::protobuf::InterfaceData ifs_data;
    ifs_data.mutable_node_status()->CopyFrom(data);

    std::string serialized;
    serialize_for_moos(&serialized, ifs_data);
    publish("IFS_DATA_IN", serialized);
    serialize_for_moos(&serialized, data);
    publish("IFS_NODE_STATUS", serialized);

    // IFS_RAW_IN

    // Hemisphere Lat_a (N/S) & Long_b (E/W)
    std::string Lat_a;
    std::string Long_b;

    if (latitude < 0.0)
        Lat_a = "S";
    else
        Lat_a = "N";

    if (longitude < 0.0)
        Long_b = "W";
    else
        Long_b = "E";

    latitude = fabs(latitude);
    longitude = fabs(longitude);

    // Convert Decimal Degrees to BF NMEA standard
    // Latitude llll.ll - first 2 digits are decimal degrees
    // Longitude yyyyy.yy - first 3 are decimal degrees

    int lat_degrees = std::floor(latitude);
    int lat_minutes = std::floor((latitude - lat_degrees) * 60);
    int lat_ten_thousandth_minutes =
        std::floor(((latitude - lat_degrees) * 60 - lat_minutes) * 10000);
    double nmea_lat = lat_degrees * 100 + lat_minutes + 0.0001 * lat_ten_thousandth_minutes;

    int lon_degrees = std::floor(longitude);
    int lon_minutes = std::floor((longitude - lon_degrees) * 60);
    int lon_ten_thousandth_minutes =
        std::floor(((longitude - lon_degrees) * 60 - lon_minutes) * 10000);

    double nmea_lon = lon_degrees * 100 + lon_minutes + 0.0001 * lon_ten_thousandth_minutes;
    std::cout << "nmea_lon = " << nmea_lon << std::endl;

    // Navigation message

    std::string lattitude_str = doubleToString(nmea_lat, 4);
    if (lat_degrees < 1)
        lattitude_str = "00" + lattitude_str;
    if (lat_degrees < 10)
        lattitude_str = "0" + lattitude_str;

    std::string longitude_str = doubleToString(nmea_lon, 4);
    if (lon_degrees < 1)
        longitude_str = "000" + longitude_str;
    else if (lon_degrees < 10)
        longitude_str = "00" + longitude_str;
    else if (lon_degrees < 100)
        longitude_str = "0" + longitude_str;

    std::string gps_status = is_gps_fix ? "1" : "0";
    std::string data_packet = "$BFNVG," + SecondsSinceMidnight(3) + "," + lattitude_str + "," +
                              Lat_a + "," + longitude_str + "," + Long_b + "," + gps_status + "," +
                              doubleToString(altitude, 1) + "," + doubleToString(depth, 1) + "," +
                              doubleToString(heading_deg, 1) + ",0," +
                              doubleToString(pitch_deg, 1) + "," + SecondsSinceMidnight(3) + "*";
    data_packet += gen_NMEAchecksum(data_packet.c_str());

    send_raw_nmea(data_packet, "Navigation Update");

    // Now the navigation rate message

    std::string vel_east = doubleToString(-speed * sin(yaw_rad), 5);
    std::string vel_north = doubleToString(speed * cos(yaw_rad), 5);
    std::string vel_down = doubleToString(-speed * sin(pitch_rad), 5);

    data_packet = "$BFNVR," + SecondsSinceMidnight(3) + "," + vel_east + "," + vel_north + "," +
                  vel_down + "," + doubleToString(pitch_rate, 1) + ",1," + "0.0" + "," +
                  doubleToString(heading_rate, 1) + "," + SecondsSinceMidnight(3) + "*";
    data_packet += gen_NMEAchecksum(data_packet.c_str());

    send_raw_nmea(data_packet, "Velocity and Rate Update");
}
