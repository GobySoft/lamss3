// Copyright 2020-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cmath>
#include <numeric>
#include <sstream>

#include <Wt/Chart/WCartesianChart.h>
#include <Wt/Chart/WDataSeries.h>
#include <Wt/Utils.h>
#include <Wt/WBreak.h>
#include <Wt/WCheckBox.h>
#include <Wt/WColor.h>
#include <Wt/WComboBox.h>
#include <Wt/WContainerWidget.h>
#include <Wt/WDialog.h>
#include <Wt/WDoubleSpinBox.h>
#include <Wt/WFont.h>
#include <Wt/WGroupBox.h>
#include <Wt/WLabel.h>
#include <Wt/WLineEdit.h>
#include <Wt/WPanel.h>
#include <Wt/WPushButton.h>
#include <Wt/WStandardItem.h>
#include <Wt/WStandardItemModel.h>
#include <Wt/WTable.h>
#include <Wt/WText.h>

#include "dccl/dynamic_protobuf_manager.h"
#include "goby/time/legacy.h"
#include "goby/util/as.h"

#include "goby/acomms/protobuf/mm_driver.pb.h"

#include "liaison_icex.h"

const std::string STRIPE_ODD_CLASS = "odd";
const std::string STRIPE_EVEN_CLASS = "even";

using namespace goby::util::logger;
using goby::glog;

using namespace Wt;

lamss::icex::LiaisonICEXAcomms::LiaisonICEXAcomms(
    const goby::apps::zeromq::protobuf::LiaisonConfig& cfg)
    : goby::zeromq::LiaisonContainerWithComms<LiaisonICEXAcomms, ICEXAcommsCommsThread>(cfg),
      cfg_(cfg.GetExtension(acomms_config)),
      have_acomms_config_(false),
      driver_rx_(RX),
      driver_tx_(TX),
      mm_rx_stats_box_(nullptr),
      mm_rx_stats_note_(nullptr),
      mm_rx_stats_graph_(nullptr),
      mm_rx_stats_range_(600)
{
    for (int i = 0, n = cfg.load_shared_library_size(); i < n; ++i)
        dccl_.load_library(cfg.load_shared_library(i));

    post_to_comms(
        [=]()
        {
            std::string request("Request");
            goby_thread()->interprocess().publish<groups::acomms_config_request>(request);
        });

    timer_.setInterval(std::chrono::milliseconds(static_cast<long>(1 / cfg.update_freq() * 1.0e3)));
    timer_.timeout().connect([this](const WMouseEvent&) { loop(); });

    WPanel* dccl_panel = addNew<WPanel>();
    dccl_panel->setTitle("DCCL");
    dccl_panel->setCollapsible(true);
    dccl_panel->setCollapsed(cfg_.minimize_dccl());

    WContainerWidget* dccl_box = dccl_panel->setCentralWidget(std::make_unique<WContainerWidget>());
    dccl_box->addNew<WLabel>("Message: ");
    dccl_combo_ = dccl_box->addNew<WComboBox>();

    dccl_combo_->addItem("(Choose a message)");

    dccl_combo_->sactivated().connect([this](WString msg) { dccl_select(msg); });

    dccl_message_ = dccl_box->addNew<WPushButton>("Show .proto");
    dccl_message_->clicked().connect([this](const WMouseEvent&) { dccl_message(); });

    dccl_analyze_ = dccl_box->addNew<WPushButton>("Analyze");
    dccl_analyze_->clicked().connect([this](const WMouseEvent&) { dccl_analyze(); });

    dccl_box->addNew<WBreak>();

    dccl_message_text_ = dccl_box->addNew<WText>("");
    dccl_message_text_->hide();

    dccl_box->addNew<WBreak>();

    dccl_analyze_text_ = dccl_box->addNew<WText>("");
    dccl_analyze_text_->hide();

    WPanel* queue_panel = addNew<WPanel>();
    queue_panel->setTitle("Queue");
    queue_panel->setCollapsible(true);
    WContainerWidget* queue_box =
        queue_panel->setCentralWidget(std::make_unique<WContainerWidget>());
    queue_panel->setCollapsed(cfg_.minimize_queue());

    queue_table_ = queue_box->addNew<WTable>();
    queue_table_->setStyleClass("basic_small");
    queue_table_->setHeaderCount(1);
    queue_table_->elementAt(0, 0)->addNew<WText>("DCCL Message");
    queue_table_->elementAt(0, 1)->addNew<WText>("Queue Size");
    queue_table_->elementAt(0, 2)->addNew<WText>("Time since Receive");

    WPanel* amac_panel = addNew<WPanel>();
    amac_panel->setTitle("AMAC");
    amac_panel->setCollapsible(true);
    amac_box_ = amac_panel->setCentralWidget(std::make_unique<WContainerWidget>());
    amac_panel->setCollapsed(cfg_.minimize_amac());

    last_slot_.set_slot_index(-1);

    driver_panel_ = addNew<WPanel>();
    driver_panel_->setTitle("Driver (pAcommsHandler)");
    driver_panel_->setCollapsible(true);
    driver_box_ = driver_panel_->setCentralWidget(std::make_unique<WContainerWidget>());
    driver_panel_->setCollapsed(cfg_.minimize_driver());

    driver_tx_.box = driver_box_->addNew<WGroupBox>("Transmit");
    driver_tx_.last_time_text = driver_tx_.box->addNew<WText>();
    driver_tx_.box->clicked().connect([this](const WMouseEvent&) { driver_info(&driver_tx_); });

    driver_rx_.box = driver_box_->addNew<WGroupBox>("Receive");
    driver_rx_.last_time_text = driver_rx_.box->addNew<WText>();
    driver_rx_.box->clicked().connect([this](const WMouseEvent&) { driver_info(&driver_rx_); });

    tracker_driver_panel_ = addNew<WPanel>();
    tracker_driver_panel_->setTitle("lamss_icex_tracker");
    tracker_driver_panel_->setCollapsible(true);
    tracker_driver_box_ =
        tracker_driver_panel_->setCentralWidget(std::make_unique<WContainerWidget>());
    tracker_driver_panel_->setCollapsed(cfg_.minimize_tracker());

    // the boxes' click handlers keep pointers into tracker_beacons_
    tracker_beacons_.reserve(cfg_.tracker_num_modems());
    for (int i = 0, n = cfg_.tracker_num_modems(); i < n; ++i)
    {
        tracker_beacons_.emplace_back(i, tracker_driver_box_);

        auto& rx = tracker_beacons_.back().rx_;
        auto& tx = tracker_beacons_.back().tx_;
        auto box = tracker_beacons_.back().inside_box_;

        tx.box = box->addNew<WGroupBox>("Transmit");
        tx.last_time_text = tx.box->addNew<WText>();
        tx.box->clicked().connect([this, &tx](const WMouseEvent&) { driver_info(&tx); });
        tx.box->setInline(true);
        tx.box->setWidth(WLength(45, LengthUnit::Percentage));

        rx.box = box->addNew<WGroupBox>("Receive");
        rx.last_time_text = rx.box->addNew<WText>();
        rx.box->clicked().connect([this, &rx](const WMouseEvent&) { driver_info(&rx); });
        rx.box->setInline(true);
        rx.box->setWidth(WLength(45, LengthUnit::Percentage));
    }
    tracker_selection_.reset(new TrackerSelection(tracker_driver_box_));

    set_name("ICEXAcomms");
}

void lamss::icex::LiaisonICEXAcomms::loop()
{
    int now = goby::time::SystemClock::now<goby::time::SITime>().value();
    for (std::map<dccl::int32, QueueStats>::const_iterator it = queue_stats_.begin(),
                                                           end = queue_stats_.end();
         it != end; ++it)
    {
        if (it->second.last_rx_time > 0)
            it->second.last_rx_time_text->setText(
                "Last: " + format_seconds(now - it->second.last_rx_time) + " ago");
        else
            it->second.last_rx_time_text->setText("Never");
    }

    if (mac_bars_.count(last_slot_.slot_index()))
    {
        int seconds_into_slot = now - static_cast<int>(last_slot_.time() / 1e6);
        mac_bars_[last_slot_.slot_index()]->setValue(seconds_into_slot);

        int seconds_into_cycle = seconds_into_slot;
        for (int i = 0, n = last_slot_.slot_index(); i < n; ++i)
            seconds_into_cycle += acomms_config_.mac_cfg().slot(i).slot_seconds();
        mac_cycle_bar_->setValue(seconds_into_cycle);
    }

    update_driver_stats(now, &driver_rx_);
    update_driver_stats(now, &driver_tx_);

    for (auto& tracker_beacon : tracker_beacons_)
    {
        update_driver_stats(now, &tracker_beacon.rx_);
        update_driver_stats(now, &tracker_beacon.tx_);
    }

    update_mm_rx_stats(now);
}

void lamss::icex::LiaisonICEXAcomms::update_driver_stats(
    int now, LiaisonICEXAcomms::DriverStats* driver_stats)
{
    if (driver_stats->last_time > 0)
    {
        std::stringstream last_text;

        int bytes = 0;
        for (const auto& frame : driver_stats->last_msg_.frame()) bytes += frame.size();

        last_text << "Last: " << format_seconds(now - driver_stats->last_time)
                  << " ago | Source: " << driver_stats->last_msg_.src()
                  << " | Dest: " << driver_stats->last_msg_.dest() << " | Bytes: " << bytes;

        driver_stats->last_time_text->setText(last_text.str());

        if (now - driver_stats->last_time > 10)
            driver_stats->last_time_text->decorationStyle().setBackgroundColor(WColor());
    }
    else
    {
        driver_stats->last_time_text->setText("Never");
    }
}

void lamss::icex::LiaisonICEXAcomms::dccl_analyze()
{
    if (dccl_analyze_text_->isHidden())
    {
        dccl_analyze_->setText("Hide Analysis");
        dccl_analyze_text_->show();
    }
    else
    {
        dccl_analyze_->setText("Analyze");
        dccl_analyze_text_->hide();
    }
}

void lamss::icex::LiaisonICEXAcomms::dccl_message()
{
    if (dccl_message_text_->isHidden())
    {
        dccl_message_->setText("Hide .proto");
        dccl_message_text_->show();
    }
    else
    {
        dccl_message_->setText("Show .proto");
        dccl_message_text_->hide();
    }
}

void lamss::icex::LiaisonICEXAcomms::dccl_select(WString msg)
{
    std::string m = msg.narrow();
    m = m.substr(m.find(" ") + 1);

    const google::protobuf::Descriptor* desc = dccl::DynamicProtobufManager::find_descriptor(m);
    if (desc)
    {
        std::stringstream ss;
        std::lock_guard<std::mutex> l(dccl_mutex_);
        dccl_.info(desc, &ss);
        dccl_analyze_text_->setText("<pre>" + Utils::htmlEncode(ss.str()) + "</pre>");

        std::string proto = desc->DebugString();
        // boost::replace_all(proto, "\n", " ");
        // boost::replace_all(proto, ";", ";\n");
        // boost::replace_all(proto, "} ", "}\n");
        dccl_message_text_->setText("<pre>" + Utils::htmlEncode(proto) + "</pre>");
    }
    else
    {
        dccl_analyze_text_->setText("");
        dccl_message_text_->setText("");
    }
}

void lamss::icex::LiaisonICEXAcomms::handle_acomms_config_response(
    const goby::apps::moos::protobuf::pAcommsHandlerConfig& acomms_config)
{
    if (!have_acomms_config_)
    {
        acomms_config_ = acomms_config;
        process_acomms_config();
        have_acomms_config_ = true;
    }
}

void lamss::icex::LiaisonICEXAcomms::handle_acomms_queue_size(
    const goby::acomms::protobuf::QueueSize& size)
{
    if (queue_bars_.count(size.dccl_id()))
        queue_bars_[size.dccl_id()]->setValue(size.size());
}

void lamss::icex::LiaisonICEXAcomms::handle_acomms_queue_receive(
    std::shared_ptr<const google::protobuf::Message> msg)
{
    if (queue_stats_.count(dccl_.id(msg->GetDescriptor())))
    {
        queue_stats_[dccl_.id(msg->GetDescriptor())].last_rx_time =
            goby::time::SystemClock::now<goby::time::SITime>().value();
        queue_stats_[dccl_.id(msg->GetDescriptor())].last_rx_msg = msg;
    }
}

void lamss::icex::LiaisonICEXAcomms::handle_acomms_mac_slot_start(
    const goby::acomms::protobuf::ModemTransmission& slot)
{
    if (mac_slots_.count(last_slot_.slot_index()))
    {
        mac_slots_[last_slot_.slot_index()]->decorationStyle().setBackgroundColor(WColor());
        mac_slots_[last_slot_.slot_index()]->decorationStyle().setForegroundColor(WColor());
        mac_bars_[last_slot_.slot_index()]->setHidden(true);
    }

    last_slot_ = slot;

    if (mac_slots_.count(last_slot_.slot_index()))
    {
        mac_bars_[last_slot_.slot_index()]->setHidden(false);
        mac_slots_[last_slot_.slot_index()]->decorationStyle().setBackgroundColor(
            goby::zeromq::goby_orange);
        mac_slots_[last_slot_.slot_index()]->decorationStyle().setForegroundColor(
            WColor(StandardColor::White));
    }
}

void lamss::icex::LiaisonICEXAcomms::handle_acomms_modem_transmit(
    const goby::acomms::protobuf::ModemTransmission& tx_msg)
{
    bool tx_good = true;

    for (int i = 0, n = tx_msg.GetExtension(goby::acomms::micromodem::protobuf::transmission)
                            .transmit_stat_size();
         i < n; ++i)
        tx_good =
            tx_good && (tx_msg.GetExtension(goby::acomms::micromodem::protobuf::transmission)
                            .transmit_stat(i)
                            .mode() == goby::acomms::micromodem::protobuf::TRANSMIT_SUCCESSFUL);

    handle_modem_message(&driver_tx_, tx_good, tx_msg);
}

void lamss::icex::LiaisonICEXAcomms::handle_acomms_modem_receive(
    const goby::acomms::protobuf::ModemTransmission& rx_msg)
{
    bool rx_good = true;
    for (int i = 0, n = rx_msg.GetExtension(goby::acomms::micromodem::protobuf::transmission)
                            .receive_stat_size();
         i < n; ++i)
        rx_good = rx_good && (rx_msg.GetExtension(goby::acomms::micromodem::protobuf::transmission)
                                  .receive_stat(i)
                                  .mode() == goby::acomms::micromodem::protobuf::RECEIVE_GOOD);

    handle_modem_message(&driver_rx_, rx_good, rx_msg);
    add_mm_rx_stats(rx_msg);
}

void lamss::icex::LiaisonICEXAcomms::handle_tracker_modem_transmit(
    const lamss::core::NamedModemTransmission& tagged_tx_msg)
{
    const auto& tx_msg = tagged_tx_msg.msg();
    if (tagged_tx_msg.index() >= 0 &&
        tagged_tx_msg.index() < static_cast<int>(tracker_beacons_.size()))
    {
        bool tx_good = true;

        for (int i = 0, n = tx_msg.GetExtension(goby::acomms::micromodem::protobuf::transmission)
                                .transmit_stat_size();
             i < n; ++i)
            tx_good =
                tx_good && (tx_msg.GetExtension(goby::acomms::micromodem::protobuf::transmission)
                                .transmit_stat(i)
                                .mode() == goby::acomms::micromodem::protobuf::TRANSMIT_SUCCESSFUL);

        handle_modem_message(&tracker_beacons_[tagged_tx_msg.index()].tx_, tx_good, tx_msg);
    }
}

void lamss::icex::LiaisonICEXAcomms::handle_tracker_modem_receive(
    const lamss::core::NamedModemTransmission& tagged_rx_msg)
{
    const auto& rx_msg = tagged_rx_msg.msg();

    if (tagged_rx_msg.index() >= 0 &&
        tagged_rx_msg.index() < static_cast<int>(tracker_beacons_.size()))
    {
        bool rx_good = true;
        for (int i = 0, n = rx_msg.GetExtension(goby::acomms::micromodem::protobuf::transmission)
                                .receive_stat_size();
             i < n; ++i)
            rx_good =
                rx_good && (rx_msg.GetExtension(goby::acomms::micromodem::protobuf::transmission)
                                .receive_stat(i)
                                .mode() == goby::acomms::micromodem::protobuf::RECEIVE_GOOD);

        handle_modem_message(&tracker_beacons_[tagged_rx_msg.index()].rx_, rx_good, rx_msg);
    }
}

void lamss::icex::LiaisonICEXAcomms::handle_tracker_notification(
    const lamss::icex::TransmitChangeNotification& notification)
{
    tracker_selection_->process_notification(notification);
}

void lamss::icex::LiaisonICEXAcomms::handle_modem_message(
    LiaisonICEXAcomms::DriverStats* driver_stats, bool good,
    const goby::acomms::protobuf::ModemTransmission& msg)
{
    if (msg.type() == goby::acomms::protobuf::ModemTransmission::ACK)
        return;

    driver_stats->last_time = msg.time() / 1e6;

    if (good)
        driver_stats->last_time_text->decorationStyle().setBackgroundColor(goby::zeromq::goby_blue);
    else
        driver_stats->last_time_text->decorationStyle().setBackgroundColor(
            goby::zeromq::goby_orange);

    driver_stats->last_msg_ = msg;
}

void lamss::icex::LiaisonICEXAcomms::process_acomms_config()
{
    std::lock_guard<std::mutex> l(dccl_mutex_);

    // load messages in queue config
    for (int i = 0, n = acomms_config_.queue_cfg().message_entry_size(); i < n; ++i)
    {
        const goby::acomms::protobuf::QueuedMessageEntry& q =
            acomms_config_.queue_cfg().message_entry(i);

        const google::protobuf::Descriptor* desc =
            dccl::DynamicProtobufManager::find_descriptor(q.protobuf_name());

        if (desc)
        {
            dccl_.load(desc);
            int id = dccl_.id(desc);
            queue_cfg_[id] = i;

            glog.is(DEBUG1) && glog << "Loaded: " << desc << ": " << q.protobuf_name() << std::endl;

            int row = queue_table_->rowCount();
            queue_table_->elementAt(row, 0)->addNew<WText>(q.protobuf_name());
            QueueBar* new_bar = queue_table_->elementAt(row, 1)->addNew<QueueBar>();

            new_bar->setMinimum(0);
            new_bar->setMaximum(q.max_queue());

            queue_bars_[id] = new_bar;

            QueueStats new_stats;
            new_stats.last_rx_time_text = queue_table_->elementAt(row, 2)->addNew<WText>(
                goby::util::as<std::string>(new_stats.last_rx_time));
            new_stats.name = q.protobuf_name();

            queue_stats_[id] = new_stats;
            QueueStats* stats = &queue_stats_[id];
            queue_table_->elementAt(row, 2)->clicked().connect([stats](const WMouseEvent&)
                                                               { stats->info(); });

            WPushButton* info = queue_table_->elementAt(row, 3)->addNew<WPushButton>("Queue Info");
            info->clicked().connect([this, id](const WMouseEvent&) { queue_info(id); });

            WPushButton* flush = queue_table_->elementAt(row, 4)->addNew<WPushButton>("Clear");
            flush->clicked().connect([this, id](const WMouseEvent&) { queue_flush(id); });

            if (row & 1)
                queue_table_->rowAt(row)->setStyleClass(STRIPE_ODD_CLASS);
            else
                queue_table_->rowAt(row)->setStyleClass(STRIPE_EVEN_CLASS);
        }
        else
        {
            glog.is(WARN) && glog << "Cannot find message: " << q.protobuf_name() << std::endl;
        }
    }

    // load DCCL messages into drop down box
    for (std::map<dccl::int32, const google::protobuf::Descriptor*>::const_iterator
             it = dccl_.loaded().begin(),
             it_end = dccl_.loaded().end();
         it != it_end; ++it)
    {
        dccl_combo_->addItem(
            std::string(goby::util::as<std::string>(it->first) + ": " + it->second->full_name()));
    }

    WContainerWidget* mac_top_box = amac_box_->addNew<WContainerWidget>();

    mac_top_box->addNew<WText>("Number of slots in the cycle: " +
                               goby::util::as<std::string>(acomms_config_.mac_cfg().slot_size()) +
                               ".");
    mac_cycle_bar_ = mac_top_box->addNew<MACBar>();
    mac_cycle_bar_->setMinimum(0);
    int cycle_length = 0;
    for (int i = 0, n = acomms_config_.mac_cfg().slot_size(); i < n; ++i)
        cycle_length += acomms_config_.mac_cfg().slot(i).slot_seconds();

    mac_cycle_bar_->setMaximum(cycle_length);
    mac_cycle_bar_->setFloatSide(Side::Right);

    mac_top_box->addNew<WText>("<hr/>");

    mac_slot_style_.setBorder(WBorder(BorderStyle::Solid, BorderWidth::Thin));
    for (int i = 0, n = acomms_config_.mac_cfg().slot_size(); i < n; ++i)
    {
        const goby::acomms::protobuf::ModemTransmission& slot = acomms_config_.mac_cfg().slot(i);

        WContainerWidget* box = amac_box_->addNew<WContainerWidget>();
        box->setDecorationStyle(mac_slot_style_);
        box->clicked().connect([this, i](const WMouseEvent&) { mac_info(i); });

        double height = std::log10(slot.slot_seconds());
        box->setPadding(WLength(height / 2, LengthUnit::FontEm), Side::Top | Side::Bottom);
        box->setPadding(WLength(3), Side::Right | Side::Left);
        box->setMargin(WLength(3));
        box->resize(WLength(), WLength(1 + height, LengthUnit::FontEm));

        std::string slot_text;
        if (!slot.has_src())
        {
            slot_text = "Empty slot";
        }
        else if (slot.type() == goby::acomms::protobuf::ModemTransmission::DATA)
        {
            std::stringstream ss;
            ss << "Data Slot | Source: " << slot.src();
            ss << " | Dest: "
               << (slot.dest() == -1 ? std::string("any") : std::to_string(slot.dest()));
            ss << " | Rate: " << slot.rate();
            slot_text = ss.str();
        }
        else if (slot.type() == goby::acomms::protobuf::ModemTransmission::DRIVER_SPECIFIC &&
                 slot.GetExtension(goby::acomms::micromodem::protobuf::transmission).type() ==
                     goby::acomms::micromodem::protobuf::MICROMODEM_FLEXIBLE_DATA)
        {
            std::stringstream ss;
            ss << "Data Slot (Micro-Modem FDP) | Source: " << slot.src();
            ss << " | Dest: "
               << (slot.dest() == -1 ? std::string("any") : std::to_string(slot.dest()));
            ss << " | Rate: " << slot.rate();
            slot_text = ss.str();
        }
        else
        {
            slot_text = slot.DebugString();
        }

        box->addNew<WText>(slot_text);

        MACBar* new_bar = box->addNew<MACBar>();
        new_bar->setMinimum(0);
        new_bar->setMaximum(slot.slot_seconds());
        new_bar->setFloatSide(Side::Right);
        new_bar->setHidden(true);

        mac_bars_[i] = new_bar;

        mac_slots_[i] = box;
    }

    driver_panel_->setTitle("Driver: " + goby::acomms::protobuf::DriverType_Name(
                                             acomms_config_.driver_cfg().driver_type()));

    const auto driver_type = acomms_config_.driver_cfg().driver_type();
    // lamss_icex_tracker relays its buoys' Micro-Modem receptions to a UDP driver
    if (driver_type == goby::acomms::protobuf::DRIVER_WHOI_MICROMODEM ||
        driver_type == goby::acomms::protobuf::DRIVER_UDP)
    {
        mm_rx_stats_box_ = driver_box_->addNew<WGroupBox>("WHOI Micro-Modem Receive Statistics");
        mm_rx_stats_note_ = mm_rx_stats_box_->addNew<WText>(
            "No Micro-Modem receive statistics (PSK or FDP receptions) in this range. Simulated "
            "(netsim) receptions carry none.");
        mm_rx_stats_box_->addNew<WBreak>();
        mm_rx_stats_model_ = std::make_shared<WStandardItemModel>(0, MAX_COLUMN + 1);

        mm_rx_stats_graph_ =
            mm_rx_stats_box_->addNew<Chart::WCartesianChart>(Chart::ChartType::Scatter);
        mm_rx_stats_graph_->setModel(mm_rx_stats_model_);
        mm_rx_stats_graph_->setXSeriesColumn(ELAPSED_COLUMN);

        for (int i = MSE_COLUMN, n = MAX_COLUMN; i <= n; ++i)
        {
            auto s = std::make_unique<Chart::WDataSeries>(i, Chart::SeriesType::Line);
            Chart::MarkerType type;
            switch (i)
            {
                default:
                case MSE_COLUMN: type = Chart::MarkerType::Circle; break;
                case SNR_IN_COLUMN: type = Chart::MarkerType::Square; break;
                case SNR_OUT_COLUMN: type = Chart::MarkerType::Cross; break;
                case DOPPLER_COLUMN: type = Chart::MarkerType::Triangle; break;
                case PERCENT_BAD_FRAMES_COLUMN: type = Chart::MarkerType::XCross; break;
            }
            s->setMarker(type);
            s->setHidden(true);
            mm_rx_stats_graph_->addSeries(std::move(s));
        }

        mm_rx_stats_graph_->axis(Chart::Axis::X).setTitle("Seconds ago");

        mm_rx_stats_model_->setHeaderData(MSE_COLUMN, std::string("MSE"));
        mm_rx_stats_model_->setHeaderData(SNR_IN_COLUMN, std::string("SNR In"));
        mm_rx_stats_model_->setHeaderData(SNR_OUT_COLUMN, std::string("SNR Out"));
        mm_rx_stats_model_->setHeaderData(DOPPLER_COLUMN, std::string("Doppler"));
        mm_rx_stats_model_->setHeaderData(PERCENT_BAD_FRAMES_COLUMN, std::string("% bad frames"));

        mm_rx_stats_graph_->setPlotAreaPadding(120, Side::Right);
        mm_rx_stats_graph_->setPlotAreaPadding(50, Side::Left);
        mm_rx_stats_graph_->setPlotAreaPadding(40, Side::Top | Side::Bottom);
        mm_rx_stats_graph_->setMargin(10, Side::Top | Side::Bottom); // add margin vertically
        mm_rx_stats_graph_->setMargin(WLength::Auto,
                                      Side::Left | Side::Right); // center horizontally
        mm_rx_stats_graph_->resize(WLength(40, LengthUnit::FontEm), 300);

        mm_rx_stats_graph_->setLegendEnabled(true);

        mm_range(mm_rx_stats_range_);

        mm_rx_stats_graph_->axis(Chart::Axis::Y1).setVisible(false);
        mm_rx_stats_graph_->axis(Chart::Axis::Y1).setVisible(false);

        WGroupBox* y1axis_group = mm_rx_stats_box_->addNew<WGroupBox>("Y1 Axis");
        y1axis_group->resize(WLength(45, LengthUnit::Percentage), WLength::Auto);
        y1axis_group->setInline(true);
        WGroupBox* y2axis_group = mm_rx_stats_box_->addNew<WGroupBox>("Y2 Axis");
        y2axis_group->resize(WLength(45, LengthUnit::Percentage), WLength::Auto);
        y2axis_group->setInline(true);
        for (int i = MSE_COLUMN, n = MAX_COLUMN; i <= n; ++i)
        {
            for (int j = 0, m = 2; j < m; ++j)
            {
                mm_rx_chks_[i][j] =
                    (j == 0 ? y1axis_group : y2axis_group)
                        ->addNew<WCheckBox>(asString(mm_rx_stats_model_->headerData(i)));
                mm_rx_chks_[i][j]->resize(WLength(40, LengthUnit::Percentage), WLength::Auto);

                mm_rx_chks_[i][j]->checked().connect([this, i, j]() { mm_check(j, i, true); });
                mm_rx_chks_[i][j]->unChecked().connect([this, i, j]() { mm_check(j, i, false); });
            }
        }

        mm_rx_chks_[MSE_COLUMN][0]->setChecked(true);
        mm_check(0, MSE_COLUMN, true);

        mm_rx_stats_box_->addNew<WBreak>();

        mm_rx_stats_box_->addNew<WText>("X Axis Range (seconds):");

        WDoubleSpinBox* range_box = mm_rx_stats_box_->addNew<WDoubleSpinBox>();
        range_box->setMinimum(10);
        range_box->setMaximum(1e100);
        range_box->setSingleStep(600);
        range_box->setDecimals(0);
        range_box->setValue(mm_rx_stats_range_);
        range_box->valueChanged().connect([this](double range) { mm_range(range); });
    }
}

void lamss::icex::LiaisonICEXAcomms::mm_check(int axis, int column, bool checked)
{
    Chart::WDataSeries& s = mm_rx_stats_graph_->series(column);
    s.setHidden(!checked);
    s.bindToAxis(axis == 0 ? Chart::Axis::Y1 : Chart::Axis::Y2);

    // uncheck the corresponding other axis
    if (checked)
        mm_rx_chks_[column][axis == 0 ? 1 : 0]->setChecked(false);

    bool axis_enabled[2] = {false, false};
    for (std::map<int, std::map<int, WCheckBox*>>::iterator it = mm_rx_chks_.begin(),
                                                            end = mm_rx_chks_.end();
         it != end; ++it)
    {
        for (int i = 0, n = 2; i < n; ++i)
        {
            if (it->second[i]->isChecked())
                axis_enabled[i] = true;
        }
    }

    for (int i = 0, n = 2; i < n; ++i)
        mm_rx_stats_graph_->axis(i == 0 ? Chart::Axis::Y1 : Chart::Axis::Y2)
            .setVisible(axis_enabled[i]);
}

void lamss::icex::LiaisonICEXAcomms::mm_range(double range)
{
    mm_rx_stats_range_ = range;
    mm_rx_stats_graph_->axis(Chart::Axis::X).setRange(-mm_rx_stats_range_, 0);
    mm_rx_stats_graph_->axis(Chart::Axis::X).setLabelInterval(mm_rx_stats_range_ / 5);
}

void lamss::icex::LiaisonICEXAcomms::add_mm_rx_stats(
    const goby::acomms::protobuf::ModemTransmission& rx_msg)
{
    if (!mm_rx_stats_model_)
        return;

    auto item = [](cpp17::any value)
    {
        auto i = std::make_unique<WStandardItem>();
        i->setData(value, ItemDataRole::Display);
        return i;
    };

    const int now = goby::time::SystemClock::now<goby::time::SITime>().value();
    for (const auto& rx_stats :
         rx_msg.GetExtension(goby::acomms::micromodem::protobuf::transmission).receive_stat())
    {
        if (rx_stats.packet_type() != goby::acomms::micromodem::protobuf::PSK &&
            rx_stats.packet_type() != goby::acomms::micromodem::protobuf::FLEXIBLE_DATA_PACKET)
            continue;

        const int time = rx_stats.time() / 1e6;
        std::vector<std::unique_ptr<WStandardItem>> row;
        row.push_back(item(time));
        row.push_back(item(time - now));
        row.push_back(item(rx_stats.mse_equalizer()));
        row.push_back(item(rx_stats.snr_in()));
        row.push_back(item(rx_stats.snr_out()));
        row.push_back(item(rx_stats.doppler()));
        row.push_back(rx_stats.number_frames() > 0
                          ? item(100.0 * rx_stats.number_bad_frames() / rx_stats.number_frames())
                          : std::make_unique<WStandardItem>());
        mm_rx_stats_model_->appendRow(std::move(row));
    }

    const int excess = mm_rx_stats_model_->rowCount() - mm_rx_stats_max_rows_;
    if (excess > 0)
        mm_rx_stats_model_->removeRows(0, excess);
    mm_rx_stats_note_->setHidden(mm_rx_stats_model_->rowCount() > 0);
}

void lamss::icex::LiaisonICEXAcomms::update_mm_rx_stats(int now)
{
    if (!mm_rx_stats_model_)
        return;

    auto row_time = [this](int row)
    { return asNumber(mm_rx_stats_model_->data(row, TIME_COLUMN, ItemDataRole::Display)); };

    int expired = 0;
    while (expired < mm_rx_stats_model_->rowCount() &&
           row_time(expired) < now - mm_rx_stats_range_ - 10)
        ++expired;
    if (expired > 0)
        mm_rx_stats_model_->removeRows(0, expired);

    // each setData repaints the chart, so only write elapsed times that changed
    for (int i = 0, n = mm_rx_stats_model_->rowCount(); i < n; ++i)
    {
        const int elapsed = static_cast<int>(row_time(i)) - now;
        if (asNumber(mm_rx_stats_model_->data(i, ELAPSED_COLUMN, ItemDataRole::Display)) != elapsed)
            mm_rx_stats_model_->setData(i, ELAPSED_COLUMN, elapsed, ItemDataRole::Display);
    }

    mm_rx_stats_note_->setHidden(mm_rx_stats_model_->rowCount() > 0);
}

WString lamss::icex::QueueBar::text() const
{
    return std::string(goby::util::as<std::string>(value()) + "/" +
                       goby::util::as<std::string>(maximum()));
}

WString lamss::icex::MACBar::text() const
{
    return std::string(goby::util::as<std::string>(value()) + "/" +
                       goby::util::as<std::string>(maximum()) + " s");
}

void lamss::icex::LiaisonICEXAcomms::queue_info(int id)
{
    const google::protobuf::Descriptor* desc = 0;
    {
        std::lock_guard<std::mutex> l(dccl_mutex_);
        if (dccl_.loaded().count(id))
            desc = dccl_.loaded().find(id)->second;
    }

    if (!desc)
        return;

    glog.is(DEBUG1) && glog << "Queue info for " << desc->full_name() << std::endl;

    WDialog dialog("Queue info for " + desc->full_name());
    WContainerWidget* message_div = dialog.contents()->addNew<WContainerWidget>();
    message_div->addNew<WText>(std::string(
        "<pre>" + acomms_config_.queue_cfg().message_entry(queue_cfg_[id]).DebugString() +
        "</pre>"));

    message_div->setOverflow(Overflow::Auto);

    WPushButton* ok = dialog.contents()->addNew<WPushButton>("OK");

    dialog.rejectWhenEscapePressed();
    ok->clicked().connect(&dialog, &WDialog::accept);

    dialog.exec();
}

void lamss::icex::LiaisonICEXAcomms::mac_info(int id)
{
    WDialog dialog("AMAC Slot Info for Slot #" + goby::util::as<std::string>(id));
    WContainerWidget* message_div = dialog.contents()->addNew<WContainerWidget>();
    message_div->addNew<WText>(std::string(
        "<pre>" + Utils::htmlEncode(acomms_config_.mac_cfg().slot(id).DebugString()) + "</pre>"));

    message_div->setOverflow(Overflow::Auto);

    WPushButton* ok = dialog.contents()->addNew<WPushButton>("OK");

    dialog.rejectWhenEscapePressed();
    ok->clicked().connect(&dialog, &WDialog::accept);

    dialog.exec();
}

void lamss::icex::LiaisonICEXAcomms::driver_info(LiaisonICEXAcomms::DriverStats* driver_stats)
{
    WDialog dialog("Last Message " +
                   std::string(driver_stats->direction == RX ? "Received" : "Transmitted"));
    WContainerWidget* message_div = dialog.contents()->addNew<WContainerWidget>();

    std::string clean_msg = Utils::htmlEncode(driver_stats->last_msg_.DebugString());

    message_div->addNew<WText>(std::string("<pre>") + clean_msg + std::string("</pre>"));

    message_div->setMaximumSize(800, 600);
    message_div->setOverflow(Overflow::Auto);

    WPushButton* ok = dialog.contents()->addNew<WPushButton>("OK");

    dialog.rejectWhenEscapePressed();
    ok->clicked().connect(&dialog, &WDialog::accept);

    dialog.exec();
}

void lamss::icex::LiaisonICEXAcomms::TrackerSelection::info()
{
    WDialog dialog("Last Transmit / Receive Selection");
    WContainerWidget* message_div = dialog.contents()->addNew<WContainerWidget>();
    message_div->addNew<WText>(std::string("<pre>") +
                               Utils::htmlEncode(last_notification.DebugString()) +
                               std::string("</pre>"));

    message_div->setMaximumSize(800, 600);
    message_div->setOverflow(Overflow::Auto);

    WPushButton* ok = dialog.contents()->addNew<WPushButton>("OK");

    dialog.rejectWhenEscapePressed();
    ok->clicked().connect(&dialog, &WDialog::accept);

    dialog.exec();
}

void lamss::icex::LiaisonICEXAcomms::QueueStats::info()
{
    WDialog dialog("Last Receive Message for Queue: " + name);
    WContainerWidget* message_div = dialog.contents()->addNew<WContainerWidget>();

    std::string msg;
    if (last_rx_msg)
        msg = last_rx_msg->DebugString();

    message_div->addNew<WText>(std::string("<pre>") + Utils::htmlEncode(msg) +
                               std::string("</pre>"));

    message_div->setMaximumSize(800, 600);
    message_div->setOverflow(Overflow::Auto);

    WPushButton* ok = dialog.contents()->addNew<WPushButton>("OK");

    dialog.rejectWhenEscapePressed();
    ok->clicked().connect(&dialog, &WDialog::accept);

    dialog.exec();
}

void lamss::icex::LiaisonICEXAcomms::queue_flush(int id)
{
    goby::acomms::protobuf::QueueFlush flush;
    flush.set_dccl_id(id);

    post_to_comms([=]()
                  { goby_thread()->interprocess().publish<groups::acomms_queue_flush>(flush); });
}

std::string lamss::icex::LiaisonICEXAcomms::format_seconds(int sec)
{
    if (sec < 60)
        return goby::util::as<std::string>(sec) + " s";
    else
        return goby::util::as<std::string>(sec / 60) + ":" + ((sec % 60 < 10) ? "0" : "") +
               goby::util::as<std::string>(sec % 60);
}
