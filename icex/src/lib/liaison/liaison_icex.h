// Copyright 2020-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LAMSS_ICEX_LIAISON_ICEX_H
#define LAMSS_ICEX_LIAISON_ICEX_H

#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <vector>

#include <Wt/Chart/WCartesianChart.h>
#include <Wt/WCheckBox.h>
#include <Wt/WComboBox.h>
#include <Wt/WCssDecorationStyle.h>
#include <Wt/WGroupBox.h>
#include <Wt/WPanel.h>
#include <Wt/WProgressBar.h>
#include <Wt/WPushButton.h>
#include <Wt/WStandardItemModel.h>
#include <Wt/WTable.h>
#include <Wt/WText.h>
#include <Wt/WTimer.h>

#include <dccl.h>

#include "goby/middleware/marshalling/cstr.h"
#include "goby/moos/protobuf/pAcommsHandler_config.pb.h"
#include "goby/zeromq/liaison/liaison_container.h"

#include "lamss/core/groups.h"
#include "lamss/core/tagged_acomms.pb.h"
#include "lamss/icex/groups.h"
#include "lamss/icex/icex_tracking.pb.h"

#include "liaison_icex_config.pb.h"

namespace lamss
{
namespace icex
{
class QueueBar : public Wt::WProgressBar
{
  public:
    Wt::WString text() const override;
};

class MACBar : public Wt::WProgressBar
{
  public:
    Wt::WString text() const override;
};

class ICEXAcommsCommsThread;

class LiaisonICEXAcomms
    : public goby::zeromq::LiaisonContainerWithComms<LiaisonICEXAcomms, ICEXAcommsCommsThread>
{
  public:
    LiaisonICEXAcomms(const goby::apps::zeromq::protobuf::LiaisonConfig& cfg);

  private:
    void process_acomms_config();

    void loop();

    void handle_acomms_config_response(
        const goby::apps::moos::protobuf::pAcommsHandlerConfig& acomms_config);
    void handle_acomms_queue_size(const goby::acomms::protobuf::QueueSize& size);
    void handle_acomms_queue_receive(std::shared_ptr<const google::protobuf::Message> msg);
    void handle_acomms_mac_slot_start(const goby::acomms::protobuf::ModemTransmission& slot);
    void handle_acomms_modem_transmit(const goby::acomms::protobuf::ModemTransmission& tx_msg);
    void handle_acomms_modem_receive(const goby::acomms::protobuf::ModemTransmission& rx_msg);

    void handle_tracker_modem_transmit(const lamss::core::NamedModemTransmission& tx_msg);
    void handle_tracker_modem_receive(const lamss::core::NamedModemTransmission& rx_msg);
    void handle_tracker_notification(const lamss::icex::TransmitChangeNotification& notification);

    void dccl_analyze();
    void dccl_select(Wt::WString msg);
    void dccl_message();

    void queue_info(int id);
    void queue_flush(int id);

    void mac_info(int id);

    struct DriverStats;
    void update_driver_stats(int now, DriverStats* driver_stats);
    void handle_modem_message(DriverStats* driver_stats, bool good,
                              const goby::acomms::protobuf::ModemTransmission& msg);

    void driver_info(DriverStats* driver_stats);
    void mm_check(int axis, int column, bool checked);
    void mm_range(double range);
    void add_mm_rx_stats(const goby::acomms::protobuf::ModemTransmission& rx_msg);
    void update_mm_rx_stats(int now);

    void focus() override { timer_.start(); }

    void unfocus() override { timer_.stop(); }

    std::string format_seconds(int sec);

  private:
    std::mutex dccl_mutex_;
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
        void info();

        std::string name;
        std::shared_ptr<const google::protobuf::Message> last_rx_msg;
        int last_rx_time;
        Wt::WText* last_rx_time_text;
    };
    std::map<dccl::int32, QueueStats> queue_stats_;

    const ICEXAcommsConfig& cfg_;
    goby::apps::moos::protobuf::pAcommsHandlerConfig acomms_config_;
    bool have_acomms_config_;

    Wt::WPanel* driver_panel_;
    Wt::WContainerWidget* driver_box_;

    Wt::WPanel* tracker_driver_panel_;
    Wt::WContainerWidget* tracker_driver_box_;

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
            : inside_box_(parent->addNew<Wt::WGroupBox>(
                  id == 0 ? std::string("Hydrohole")
                          : (std::string("Buoy ") + std::to_string(id)))),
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
            : box(parent->addNew<Wt::WGroupBox>("Tx/Rx Selection")),
              text(box->addNew<Wt::WText>("Current selection not known"))
        {
            box->clicked().connect([this](const Wt::WMouseEvent&) { info(); });
        }

        void info();

        Wt::WGroupBox* box;
        Wt::WText* text;

        lamss::icex::TransmitChangeNotification last_notification;
        void process_notification(const lamss::icex::TransmitChangeNotification& notification)
        {
            last_notification = notification;
            std::stringstream selection_text;
            selection_text << "Mode: " << lamss::icex::SelectionMode_Name(notification.mode())
                           << "<br/>" << "Transmit Buoy: "
                           << lamss::icex::TransmitBeacon_Name(notification.beacon()) << "<br/>"
                           << "Receive layer: "
                           << lamss::icex::ReceptionLayer_Name(notification.rx_layer()) << "<br/>"
                           << "Metric: " << lamss::icex::OptimizeMetric_Name(notification.metric())
                           << std::endl;
            text->setText(selection_text.str());
        }
    };

    std::unique_ptr<TrackerSelection> tracker_selection_;

    Wt::WGroupBox* mm_rx_stats_box_;
    Wt::WText* mm_rx_stats_note_;
    std::shared_ptr<Wt::WStandardItemModel> mm_rx_stats_model_;
    Wt::Chart::WCartesianChart* mm_rx_stats_graph_;
    static constexpr int mm_rx_stats_max_rows_{1000};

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
            .subscribe<groups::acomms_config_response,
                       goby::apps::moos::protobuf::pAcommsHandlerConfig>(
                [this](const goby::apps::moos::protobuf::pAcommsHandlerConfig& acomms_config) {
                    tab_->post_to_wt([=]() { tab_->handle_acomms_config_response(acomms_config); });
                });

        interprocess().subscribe<groups::acomms_queue_size, goby::acomms::protobuf::QueueSize>(
            [this](const goby::acomms::protobuf::QueueSize& size)
            { tab_->post_to_wt([=]() { tab_->handle_acomms_queue_size(size); }); });

        interprocess()
            .subscribe_type_regex<groups::acomms_queue_receive, google::protobuf::Message>(
                [this](std::shared_ptr<const google::protobuf::Message> msg, const std::string&)
                { tab_->post_to_wt([=]() { tab_->handle_acomms_queue_receive(msg); }); });

        interprocess()
            .subscribe<lamss::core::groups::acomms_mac_slot_start,
                       goby::acomms::protobuf::ModemTransmission>(
                [this](const goby::acomms::protobuf::ModemTransmission& slot)
                { tab_->post_to_wt([=]() { tab_->handle_acomms_mac_slot_start(slot); }); });

        interprocess()
            .subscribe<groups::acomms_modem_transmit, goby::acomms::protobuf::ModemTransmission>(
                [this](const goby::acomms::protobuf::ModemTransmission& tx_msg)
                { tab_->post_to_wt([=]() { tab_->handle_acomms_modem_transmit(tx_msg); }); });

        interprocess()
            .subscribe<groups::acomms_modem_receive, goby::acomms::protobuf::ModemTransmission>(
                [this](const goby::acomms::protobuf::ModemTransmission& rx_msg)
                { tab_->post_to_wt([=]() { tab_->handle_acomms_modem_receive(rx_msg); }); });

        interprocess().subscribe<groups::icex_tracker_mm_rx, lamss::core::NamedModemTransmission>(
            [this](const lamss::core::NamedModemTransmission& rx_msg)
            { tab_->post_to_wt([=]() { tab_->handle_tracker_modem_receive(rx_msg); }); });

        interprocess().subscribe<groups::icex_tracker_mm_tx, lamss::core::NamedModemTransmission>(
            [this](const lamss::core::NamedModemTransmission& tx_msg)
            { tab_->post_to_wt([=]() { tab_->handle_tracker_modem_transmit(tx_msg); }); });

        interprocess()
            .subscribe<groups::icex_transmit_change_notification,
                       lamss::icex::TransmitChangeNotification>(
                [this](const lamss::icex::TransmitChangeNotification& notification)
                { tab_->post_to_wt([=]() { tab_->handle_tracker_notification(notification); }); });
    }
    ~ICEXAcommsCommsThread() {}

  private:
    friend class LiaisonICEXAcomms;
    LiaisonICEXAcomms* tab_;
};

} // namespace icex
} // namespace lamss

#endif
