# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura under the ice for ICEX20: acomms through netsim to the camp's tracking range, its op region
and abort point following the camp, its altitude measured up to the ice and kept clear of it, and no
towed array or its simulators. Its 25 kHz modem (ID 14, its modem ID plus 10, as in 2020) listens on
the camp's 25 kHz network until the topside's VehicleTransmitSelection makes it the one Macrura
transmits on (pICEXNav's `transmit_swap`)."""

from lamss.mission import by_mode, remove, replace
from missions.component.acomms.netsim import NetsimAcomms
from missions.component.acomms.udp import UdpAcomms
from missions.component.icex_nav import IcexNav
from missions.component.icex_tracker import TRACKING_TIME_FIELDS
from missions.component.replay import TIME_FIELDS, Replay
from missions.component.sonar.passive import PassiveSonar
from missions.platform.auv.propellor.bluefin21 import SENSOR_SIM
from missions.platform.auv.propellor.bluefin21.macrura import Macrura


class MacruraIce(Macrura):
    components = remove(replace(Macrura.components, UdpAcomms,
                                NetsimAcomms(listen=[{"network": "25khz", "modem_id": 14}], swap_on_reset=True)),
                        PassiveSonar) + [by_mode(sim=IcexNav(transmit_swap=True), run=IcexNav)]
    subsystems = remove(Macrura.subsystems, SENSOR_SIM)
    replay_components = replace(Macrura.replay_components, Replay,
                                Replay(time_fields=TIME_FIELDS + TRACKING_TIME_FIELDS))
    overrides = {"subsystem.main.component.mission_manager.follow_reference.enabled": True,
                 # pAcommsHandler's configuration on Goby, as on the camp
                 "subsystem.main.component.interprocess.gateway_plugins": ["liblamss_icex_moos_gateway_plugin.so"],
                 "subsystem.main.component.auv_behaviors.inverted_dvl": True,
                 "subsystem.frontseat_sim.component.frontseat_sim.ice.track": True}
