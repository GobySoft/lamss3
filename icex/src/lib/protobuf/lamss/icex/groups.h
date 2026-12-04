// Copyright 2020-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef LAMSS_ICEX_GROUPS_H
#define LAMSS_ICEX_GROUPS_H

#include "goby/middleware/group.h"

namespace lamss
{
namespace icex
{
namespace groups
{
constexpr goby::middleware::Group icex_tracker_mm_tx{"icex_tracker_mm_tx"};
constexpr goby::middleware::Group icex_tracker_mm_rx{"icex_tracker_mm_rx"};
constexpr goby::middleware::Group icex_tracker_udp_tx{"icex_tracker_udp_tx"};
constexpr goby::middleware::Group icex_tracker_udp_rx{"icex_tracker_udp_rx"};

constexpr goby::middleware::Group icex_selection_request{"icex_selection_request"};
constexpr goby::middleware::Group icex_transmit_change_notification{
    "icex_transmit_change_notification"};

constexpr goby::middleware::Group icex_tracker_mm_cfg{"icex_tracker_mm_cfg"};

constexpr goby::middleware::Group optimizer_data{"lamss::icex::optimizer_data"};

// liaison icex tab
constexpr goby::middleware::Group acomms_config_request{"lamss::icex::acomms_config_request"};
constexpr goby::middleware::Group acomms_config_response{"lamss::icex::acomms_config_response"};
constexpr goby::middleware::Group acomms_queue_size{"lamss::icex::acomms_queue_size"};
constexpr goby::middleware::Group acomms_queue_receive{"lamss::icex::acomms_queue_receive"};
constexpr goby::middleware::Group acomms_modem_transmit{"lamss::icex::acomms_modem_transmit"};
constexpr goby::middleware::Group acomms_modem_receive{"lamss::icex::acomms_modem_receive"};
constexpr goby::middleware::Group acomms_queue_flush{"lamss::icex::acomms_queue_flush"};

} // namespace groups
} // namespace icex
} // namespace lamss

#endif
