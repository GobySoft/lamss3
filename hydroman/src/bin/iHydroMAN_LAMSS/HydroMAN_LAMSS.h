// Copyright 2021-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef HydroMAN_LAMSS_HEADER
#define HydroMAN_LAMSS_HEADER

#include <map>
#include <string>

#include "MOOS/libMOOS/MOOSLib.h"
#include "goby/moos/moos_geodesy.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "lib_hydroman_protobuf/hydroman_interface.pb.h"
#include "tcp/tcp_client.h"

class HydroMAN_LAMSS : public CMOOSApp
{
  protected:
    bool OnNewMail(MOOSMSG_LIST& NewMail) override;
    bool Iterate() override;
    bool OnConnectToServer() override;
    bool OnStartUp() override;

  private:
    void RegisterVariables();
    void connectToiHydroMAN_Gateway();
    void handle_DataFromHydroMAN_interfaceMsges(const hydroman::interface::DataFromHydroMAN& msg,
                                                const boost::asio::ip::tcp::endpoint& ep);
    void handle_ifs_data(const CMOOSMsg& msg);
    void handle_ifs_raw(const CMOOSMsg& msg);
    void handle_track_update(const CMOOSMsg& msg);
    void handle_utm_update();
    void handle_glider_mode(bool gliding);
    void handle_actuator_data(const CMOOSMsg& msg);
    bool parse_actuators(const std::string& spec);
    template <typename Data> void write(const Data& data)
    {
        if (client_->connected())
            client_->write(data);
    }

  private:
    goby::moos::CMOOSGeodesy m_Geodesy;
    double m_lat_origin{0};
    double m_lon_origin{0};

    boost::asio::io_service io_;
    std::shared_ptr<hydroman::tcp_client> client_{hydroman::tcp_client::create(io_)};
    unsigned short m_hm_gateway_port{0};
    std::string m_hm_gateway_ip_str{"127.0.0.1"};

    bool gps_locked{false};
    std::string m_vehicle_name;
    double m_altitude{0};
    int utm_datum_update_cnt{0};
    int m_act_id_prop{21};

    enum class ActuatorValue
    {
        RPM,
        ANGLE,
        MASS
    };
    struct HybridActuator
    {
        ActuatorValue value;
        // HydroMAN rejects an actuator its model has no parameters for in the current mode
        int mode_id{-1};
    };
    // a hybrid UUV's actuators that HydroMAN models, by id
    std::map<int, HybridActuator> m_hybrid_actuators;
    int m_prop_mode_id{1};
    int m_glider_mode_id{2};
    int m_mode_id{1};
};

#endif
