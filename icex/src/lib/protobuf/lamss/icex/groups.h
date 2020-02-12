#pragma once

#include <boost/mpl/string.hpp>
#include <boost/mpl/vector_c.hpp>

#include "goby/middleware/group.h"

namespace lamss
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

} // namespace groups
} // namespace lamss
