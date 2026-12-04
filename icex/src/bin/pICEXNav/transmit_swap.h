// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LAMSS_ICEX_PICEXNAV_TRANSMIT_SWAP_H
#define LAMSS_ICEX_PICEXNAV_TRANSMIT_SWAP_H

#include <optional>

#include "goby/acomms/protobuf/amac.pb.h"
#include "goby/moos/protobuf/pAcommsHandler_config.pb.h"

#include "lamss/icex/icex_tracking.pb.h"

namespace lamss
{
namespace icex
{
// The MAC cycle to assign to this vehicle's pAcommsHandler when its transmissions move from
// `current` to `requested`, or none when they stay where they are
inline std::optional<goby::acomms::protobuf::MACUpdate>
transmit_swap_cycle(VehicleTransmitSelection::TransmitModem current,
                    VehicleTransmitSelection::TransmitModem requested,
                    const goby::acomms::protobuf::MACUpdate& cycle_10khz,
                    const goby::acomms::protobuf::MACUpdate& cycle_25khz, int modem_id)
{
    if (requested == current)
        return std::nullopt;
    auto cycle = requested == VehicleTransmitSelection::TRANSMIT_25KHZ ? cycle_25khz : cycle_10khz;
    cycle.set_src(modem_id);
    cycle.set_dest(modem_id);
    cycle.set_update_type(goby::acomms::protobuf::MACUpdate::ASSIGN);
    return cycle;
}

// The modem pAcommsHandler transmits on, from its configuration: the 25 kHz one once its listen
// driver has the vehicle's modem ID; none when no driver has it
inline std::optional<VehicleTransmitSelection::TransmitModem>
transmit_modem(const goby::apps::moos::protobuf::pAcommsHandlerConfig& acomms, int modem_id)
{
    if (acomms.driver_cfg().modem_id() == modem_id)
        return VehicleTransmitSelection::TRANSMIT_10KHZ;
    for (const auto& listen : acomms.listen_driver_cfg())
        if (listen.modem_id() == modem_id)
            return VehicleTransmitSelection::TRANSMIT_25KHZ;
    return std::nullopt;
}
} // namespace icex
} // namespace lamss

#endif
