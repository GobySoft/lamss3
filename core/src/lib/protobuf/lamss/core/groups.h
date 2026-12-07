// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef LAMSS_CORE_GROUPS_H
#define LAMSS_CORE_GROUPS_H

#include "goby/middleware/group.h"

namespace lamss
{
namespace core
{
namespace groups
{
constexpr goby::middleware::Group pAcommsHandler_multiplex{"lamss::goby::pAcommsHandler_multiplex"};
constexpr goby::middleware::Group acomms_ack_original{"lamss::moos::ACOMMS_ACK_ORIGINAL"};
constexpr goby::middleware::Group acomms_expire{"lamss::moos::ACOMMS_EXPIRE"};
constexpr goby::middleware::Group acomms_mac_slot_start{"lamss::moos::ACOMMS_MAC_SLOT_START"};

constexpr goby::middleware::Group lamss_status_in{"lamss::moos::LAMSS_STATUS_IN"};

constexpr goby::middleware::Group node_report{"lamss::moos::NODE_REPORT"};
constexpr goby::middleware::Group node_report_out{"lamss::moos::NODE_REPORT::out"};

constexpr goby::middleware::Group view_geometry{"lamss::moos::view_geometry"};

constexpr goby::middleware::Group acomms_raw_in{"lamss::moos::acomms_raw_in"};
constexpr goby::middleware::Group acomms_raw_out{"lamss::moos::acomms_raw_out"};

constexpr goby::middleware::Group hydroman_health{"lamss::groups::hydroman_health"};

// recorded MOOS variables (lamss.core.MOOSVariable), on this group or a subgroup "<group>::<name>"
constexpr goby::middleware::Group replay_moos{"lamss::replay::moos"};

} // namespace groups
} // namespace core
} // namespace lamss

#endif
