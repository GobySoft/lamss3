/************************************************************/
/*    NAME: Supun Randeni                                              */
/*    ORGN: MIT                                             */
/*    FILE: HydroMAN_LAMSS.h                                          */
/*    DATE:                                                 */
/************************************************************/

#ifndef HydroMAN_LAMSS_HEADER
#define HydroMAN_LAMSS_HEADER

#include "MOOS/libMOOS/MOOSLib.h"
#include "goby/middleware/frontseat/bluefin/bluefin.pb.h"
#include "goby/middleware/protobuf/frontseat.pb.h"
#include "goby/moos/moos_geodesy.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "goby/util/linebasedcomms/nmea_sentence.h"
#include "ivp/NodeRecord.h"
#include "lamss/lib_lamss_protobuf/hybrid_uuv_frontseat.pb.h"
#include "lamss/lib_lamss_protobuf/hydroman_internal.pb.h"
#include "lamss/lib_newmat10D/newmatap.h"
#include "lib_hydroman_protobuf/hydroman_interface.pb.h"
#include "tcp/tcp_client.h"

using namespace boost;
using goby::util::NMEASentence;

class HydroMAN_LAMSS : public CMOOSApp
{
  public:
    HydroMAN_LAMSS();
    ~HydroMAN_LAMSS();

  protected: // Standard MOOSApp functions to overload
    bool OnNewMail(MOOSMSG_LIST& NewMail);
    bool Iterate();
    bool OnConnectToServer();
    bool OnStartUp();

  protected:
    void RegisterVariables();
    void connectToiHydroMAN_Gateway();
    void defineIncomingInterfaceMsges();
    void handle_DataFromHydroMAN_interfaceMsges(const hydroman::interface::DataFromHydroMAN& msg,
                                                const boost::asio::ip::tcp::endpoint& ep);
    void handle_ifs_data(const CMOOSMsg& msg);
    void handle_ifs_raw(const CMOOSMsg& msg);
    void handle_icex_vehicle_tracking_msg(const CMOOSMsg& msg);
    void handle_utm_update(const CMOOSMsg& msg);

    // HydroMAN 3.0 related =================
    void handle_glider_mode(bool is_glider_mode);
    void handle_actuator_data(double rcvd_time,
                              const lamss::hybrid_uuv::protobuf::ACTUATOR_DATA& raw_act);

  private: // Configuration variables
  private: // State variables
    // Geodesy related
    goby::moos::CMOOSGeodesy m_Geodesy;
    double m_lat_origin;
    double m_lon_origin;
    bool m_new_origin = false;

    // Interface related
    boost::asio::io_service io_;
    std::shared_ptr<hydroman::tcp_client> client_{hydroman::tcp_client::create(io_)};
    unsigned short m_hm_gateway_port = 1101;
    std::string m_hm_gateway_ip_str = "127.0.0.1";

    // Data related
    bool gps_locked = false;
    std::string m_vehicle_name = "";
    double m_altitude = 0;
    int utm_datum_update_cnt = 0;

    // HydroMAN 3.0 related =====================
    bool m_is_hydroman3 = false;
    int m_glider_mode_id = 2;
    int m_prop_mode_id = 1;
    // Vehicle type, and actuator IDs
    std::string m_vehicle_type = "bluefin";
    int m_act_id_prop = 21;
    int m_act_id_top_rud = 22;
    int m_act_id_btm_rud = 23;
    int m_act_id_port_elv = 24;
    int m_act_id_stbd_elv = 25;
    int m_act_id_fwd_tt = 28;
    int m_act_id_aft_tt = 29;
    int m_act_id_port_thrust = 31;
    int m_act_id_stbd_thrust = 32;

    int m_act_id_fwdport_tt = 33;
    int m_act_id_fwdstbd_tt = 34;
    int m_act_id_aftport_tt = 35;
    int m_act_id_aftstbd_tt = 36;
    int m_act_id_port_canard = 37;
    int m_act_id_stbd_canard = 38;
};

#endif
