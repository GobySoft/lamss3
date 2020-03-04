
#ifndef LIAISONICEXACOMMS20200303H
#define LIAISONICEXACOMMS20200303H

#include <boost/thread/mutex.hpp>

#include <Wt/Chart/WCartesianChart>
#include <Wt/WCssDecorationStyle>
#include <Wt/WGroupBox>
#include <Wt/WPanel>
#include <Wt/WProgressBar>
#include <Wt/WTimer>

#include <dccl.h>

#include "goby/moos/protobuf/pAcommsHandler_config.pb.h"
#include "goby/zeromq/liaison/liaison_container.h"

#include "lamss/lib_goby3_lamss_gateway/groups.h"
#include "lamss/lib_lamss_protobuf/icex_groups.h"
#include "lamss/lib_lamss_protobuf/icex_tracking_20.pb.h"
#include "lamss/lib_lamss_protobuf/tagged_acomms.pb.h"

#include "config.pb.h"

namespace lamss
{
namespace icex
{
class QueueBar : public Wt::WProgressBar
{
  public:
    QueueBar(Wt::WContainerWidget* parent = 0) : Wt::WProgressBar(parent) {}
    Wt::WString text() const;
};

class MACBar : public Wt::WProgressBar
{
  public:
    MACBar(Wt::WContainerWidget* parent = 0) : Wt::WProgressBar(parent) {}
    Wt::WString text() const;
};

class ICEXAcommsCommsThread;

class LiaisonICEXAcomms
    : public goby::zeromq::LiaisonContainerWithComms<LiaisonICEXAcomms, ICEXAcommsCommsThread>
{
  public:
    LiaisonICEXAcomms(const goby::apps::zeromq::protobuf::LiaisonConfig& cfg,
                      Wt::WContainerWidget* parent = 0);

  private:
    void process_acomms_config();

    void loop();
    //    void moos_inbox(CMOOSMsg& msg);

    void handle_acomms_config_response(
        const goby::apps::moos::protobuf::pAcommsHandlerConfig& acomms_config);
    void handle_acomms_queue_size(const goby::acomms::protobuf::QueueSize& size);
    void handle_acomms_queue_receive(std::shared_ptr<const google::protobuf::Message> msg);
    void handle_acomms_mac_slot_start(const goby::acomms::protobuf::ModemTransmission& slot);
    void handle_acomms_modem_transmit(const goby::acomms::protobuf::ModemTransmission& tx_msg);
    void handle_acomms_modem_receive(const goby::acomms::protobuf::ModemTransmission& rx_msg);

    void handle_tracker_modem_transmit(const lamss::protobuf::NamedModemTransmission& tx_msg);
    void handle_tracker_modem_receive(const lamss::protobuf::NamedModemTransmission& rx_msg);
    void handle_tracker_notification(
        const lamss::icex::protobuf::TransmitChangeNotification& notification);

    void dccl_analyze(const Wt::WMouseEvent& event);
    void dccl_select(Wt::WString msg);
    void dccl_message(const Wt::WMouseEvent& event);

    void queue_info(const Wt::WMouseEvent& event, int id);
    void queue_flush(const Wt::WMouseEvent& event, int id);

    void mac_info(const Wt::WMouseEvent& event, int id);

    struct DriverStats;
    void update_driver_stats(int now, DriverStats* driver_stats);
    void handle_modem_message(DriverStats* driver_stats, bool good,
                              const goby::acomms::protobuf::ModemTransmission& msg);

    void driver_info(const Wt::WMouseEvent& event, DriverStats* driver_stats);
    void mm_check(int axis, int column, bool checked);
    void mm_range(double range);

    void focus() { timer_.start(); }

    void unfocus() { timer_.stop(); }

    std::string format_seconds(int sec);

  private:
    boost::mutex dccl_mutex_;
    dccl::Codec dccl_;

    Wt::WPushButton* dccl_analyze_;
    Wt::WPushButton* dccl_message_;
    Wt::WText* dccl_analyze_text_;
    Wt::WText* dccl_message_text_;
    Wt::WComboBox* dccl_combo_;
    Wt::WTable* queue_table_;

    Wt::WContainerWidget* amac_box_;

    std::map<dccl::int32, QueueBar*> queue_bars_;

    // maps dccl id onto QueuedMessageEntry index
    std::map<dccl::int32, int> queue_cfg_;

    // maps index of MAC cycle to container
    std::map<int, Wt::WContainerWidget*> mac_slots_;
    std::map<int, MACBar*> mac_bars_;
    MACBar* mac_cycle_bar_;
    Wt::WCssDecorationStyle mac_slot_style_;

    struct QueueStats
    {
        QueueStats() : last_rx_time(-1) {}
        void info(const Wt::WMouseEvent& event); 

        std::string name;
        std::shared_ptr<const google::protobuf::Message> last_rx_msg;
        int last_rx_time;
        Wt::WText* last_rx_time_text;
    };
    std::map<dccl::int32, QueueStats> queue_stats_;

    const protobuf::ICEXAcommsConfig& cfg_;
    goby::apps::moos::protobuf::pAcommsHandlerConfig acomms_config_;
    bool have_acomms_config_;

    Wt::WPanel* driver_panel_;
    WContainerWidget* driver_box_;

    Wt::WPanel* tracker_driver_panel_;
    WContainerWidget* tracker_driver_box_;

    enum Direction
    {
        RX,
        TX
    };

    struct DriverStats
    {
        DriverStats(Direction d) : direction(d), last_time(-1) {}

        Direction direction;
        int last_time;
        Wt::WText* last_time_text;
        goby::acomms::protobuf::ModemTransmission last_msg_;
        Wt::WGroupBox* box;
    };

    DriverStats driver_rx_;
    DriverStats driver_tx_;

    struct TrackerBeacon
    {
        TrackerBeacon(int id, Wt::WContainerWidget* parent)
            : inside_box_(new Wt::WGroupBox(id == 0 ? std::string("Hydrohole")
                                                    : (std::string("Buoy ") + std::to_string(id)),
                                            parent)),
              rx_(RX),
              tx_(TX)
        {
        }
        Wt::WGroupBox* inside_box_;

        DriverStats rx_;
        DriverStats tx_;
    };

    std::vector<TrackerBeacon> tracker_beacons_;
    struct TrackerSelection
    {
        TrackerSelection(Wt::WContainerWidget* parent)
            : box(new Wt::WGroupBox("Tx/Rx Selection", parent)),
              text(new Wt::WText("Current selection not known", box))
        {
            box->clicked().connect(boost::bind(&TrackerSelection::info, this, _1));
        }

        void info(const Wt::WMouseEvent& event); 

        Wt::WGroupBox* box;
        Wt::WText* text;

        lamss::icex::protobuf::TransmitChangeNotification last_notification;
        void
        process_notification(const lamss::icex::protobuf::TransmitChangeNotification& notification)
        {
            last_notification = notification;
            std::stringstream selection_text;
            selection_text << "Mode: "
                           << lamss::icex::protobuf::SelectionMode_Name(notification.mode())
                           << "<br/>"
                           << "Transmit Buoy: "
                           << lamss::icex::protobuf::TransmitBeacon_Name(notification.beacon())
                           << "<br/>"
                           << "Receive layer: "
                           << lamss::icex::protobuf::ReceptionLayer_Name(notification.rx_layer())
                           << "<br/>"
                           << "Metric: "
                           << lamss::icex::protobuf::OptimizeMetric_Name(notification.metric())
                           << std::endl;
            text->setText(selection_text.str());
        }
    };

    std::unique_ptr<TrackerSelection> tracker_selection_;

    Wt::WGroupBox* mm_rx_stats_box_;
    Wt::WStandardItemModel* mm_rx_stats_model_;
    Wt::Chart::WCartesianChart* mm_rx_stats_graph_;

    enum
    {
        TIME_COLUMN = 0,
        ELAPSED_COLUMN = 1,
        MSE_COLUMN = 2,
        SNR_IN_COLUMN = 3,
        SNR_OUT_COLUMN = 4,
        DOPPLER_COLUMN = 5,
        PERCENT_BAD_FRAMES_COLUMN = 6,
        MAX_COLUMN = 6
    };

    int mm_rx_stats_range_;

    // column -> axis -> Checkbox
    std::map<int, std::map<int, Wt::WCheckBox*>> mm_rx_chks_;

    Wt::WTimer timer_;

    goby::acomms::protobuf::ModemTransmission last_slot_;

    friend class ICEXAcommsCommsThread;
};

class ICEXAcommsCommsThread : public goby::zeromq::LiaisonCommsThread<LiaisonICEXAcomms>
{
  public:
    ICEXAcommsCommsThread(LiaisonICEXAcomms* tab,
                          const goby::apps::zeromq::protobuf::LiaisonConfig& config, int index)
        : LiaisonCommsThread<LiaisonICEXAcomms>(tab, config, index), tab_(tab)
    {
        interprocess()
            .subscribe<lamss::groups::acomms_config_response,
                       goby::apps::moos::protobuf::pAcommsHandlerConfig>(
                [this](const goby::apps::moos::protobuf::pAcommsHandlerConfig& acomms_config) {
                    tab_->post_to_wt([=]() { tab_->handle_acomms_config_response(acomms_config); });
                });

        interprocess()
            .subscribe<lamss::groups::acomms_queue_size, goby::acomms::protobuf::QueueSize>(
                [this](const goby::acomms::protobuf::QueueSize& size) {
                    tab_->post_to_wt([=]() { tab_->handle_acomms_queue_size(size); });
                });

        interprocess()
            .subscribe_type_regex<lamss::groups::acomms_queue_receive, google::protobuf::Message>(
                [this](std::shared_ptr<const google::protobuf::Message> msg,
                       const std::string& type) {
                    tab_->post_to_wt([=]() { tab_->handle_acomms_queue_receive(msg); });
                });

        interprocess()
            .subscribe<lamss::groups::acomms_mac_slot_start,
                       goby::acomms::protobuf::ModemTransmission>(
                [this](const goby::acomms::protobuf::ModemTransmission& slot) {
                    tab_->post_to_wt([=]() { tab_->handle_acomms_mac_slot_start(slot); });
                });

        interprocess()
            .subscribe<lamss::groups::acomms_modem_transmit,
                       goby::acomms::protobuf::ModemTransmission>(
                [this](const goby::acomms::protobuf::ModemTransmission& tx_msg) {
                    tab_->post_to_wt([=]() { tab_->handle_acomms_modem_transmit(tx_msg); });
                });

        interprocess()
            .subscribe<lamss::groups::acomms_modem_receive,
                       goby::acomms::protobuf::ModemTransmission>(
                [this](const goby::acomms::protobuf::ModemTransmission& rx_msg) {
                    tab_->post_to_wt([=]() { tab_->handle_acomms_modem_receive(rx_msg); });
                });

        interprocess()
            .subscribe<lamss::groups::icex_tracker_mm_rx, lamss::protobuf::NamedModemTransmission>(
                [this](const lamss::protobuf::NamedModemTransmission& rx_msg) {
                    tab_->post_to_wt([=]() { tab_->handle_tracker_modem_receive(rx_msg); });
                });

        interprocess()
            .subscribe<lamss::groups::icex_tracker_mm_tx, lamss::protobuf::NamedModemTransmission>(
                [this](const lamss::protobuf::NamedModemTransmission& tx_msg) {
                    tab_->post_to_wt([=]() { tab_->handle_tracker_modem_transmit(tx_msg); });
                });

        interprocess()
            .subscribe<lamss::groups::icex_transmit_change_notification,
                       lamss::icex::protobuf::TransmitChangeNotification>(
                [this](const lamss::icex::protobuf::TransmitChangeNotification& notification) {
                    tab_->post_to_wt([=]() { tab_->handle_tracker_notification(notification); });
                });
    }
    ~ICEXAcommsCommsThread() {}

  private:
    friend class LiaisonICEXAcomms;
    LiaisonICEXAcomms* tab_;
};

} // namespace icex
} // namespace lamss

#endif
