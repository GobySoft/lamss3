// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

// Checks pICEXNav's choice of MAC cycle for a VehicleTransmitSelection: none while the vehicle stays
// on the modem it is transmitting on, else the requested modem's cycle, assigned to this vehicle's
// pAcommsHandler (src and dest its modem ID) in place of the whole cycle. Then that it reads which
// modem pAcommsHandler transmits on from its configuration, before and after
// MOVE_LISTEN_DRIVER_TO_PRIMARY has swapped the two drivers' modem IDs.

#include <iostream>

#include "transmit_swap.h"

#define CHECK(condition)                                                              \
    do {                                                                              \
        if (!(condition))                                                             \
        {                                                                             \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #condition \
                      << std::endl;                                                   \
            return 1;                                                                 \
        }                                                                             \
    } while (false)

using goby::acomms::protobuf::MACUpdate;
using lamss::icex::transmit_modem;
using lamss::icex::transmit_swap_cycle;
using lamss::icex::VehicleTransmitSelection;

namespace
{
// the vehicle's slot to `dest`, after the camp's broadcast slot
MACUpdate cycle(int dest)
{
    MACUpdate update;
    auto& camp = *update.add_slot();
    camp.set_src(1);
    camp.set_slot_seconds(15);
    auto& vehicle = *update.add_slot();
    vehicle.set_src(4);
    vehicle.set_dest(dest);
    vehicle.set_slot_seconds(15);
    return update;
}
} // namespace

int main()
{
    const auto cycle_10khz = cycle(1), cycle_25khz = cycle(16);
    const auto khz10 = VehicleTransmitSelection::TRANSMIT_10KHZ;
    const auto khz25 = VehicleTransmitSelection::TRANSMIT_25KHZ;

    CHECK(!transmit_swap_cycle(khz10, khz10, cycle_10khz, cycle_25khz, 4));
    CHECK(!transmit_swap_cycle(khz25, khz25, cycle_10khz, cycle_25khz, 4));

    auto to_25khz = transmit_swap_cycle(khz10, khz25, cycle_10khz, cycle_25khz, 4);
    CHECK(to_25khz);
    CHECK(to_25khz->src() == 4 && to_25khz->dest() == 4);
    CHECK(to_25khz->update_type() == MACUpdate::ASSIGN);
    CHECK(to_25khz->slot_size() == 2 && to_25khz->slot(1).dest() == 16);
    CHECK(to_25khz->IsInitialized());

    auto to_10khz = transmit_swap_cycle(khz25, khz10, cycle_10khz, cycle_25khz, 4);
    CHECK(to_10khz);
    CHECK(to_10khz->update_type() == MACUpdate::ASSIGN);
    CHECK(to_10khz->slot_size() == 2 && to_10khz->slot(1).dest() == 1);

    goby::apps::moos::protobuf::pAcommsHandlerConfig acomms;
    acomms.set_modem_id(4);
    acomms.mutable_driver_cfg()->set_modem_id(4);
    acomms.add_listen_driver_cfg()->set_modem_id(14);
    CHECK(transmit_modem(acomms, 4) == khz10);
    acomms.mutable_driver_cfg()->set_modem_id(14);
    acomms.mutable_listen_driver_cfg(0)->set_modem_id(4);
    CHECK(transmit_modem(acomms, 4) == khz25);
    CHECK(!transmit_modem(acomms, 5));

    std::cout << "all checks passed" << std::endl;
    return 0;
}
