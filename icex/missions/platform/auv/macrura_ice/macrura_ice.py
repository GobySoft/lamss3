# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura under the ice for ICEX20: acomms through netsim to the camp's tracking range, its op region
and abort point following the camp, its altitude measured up to the ice and kept clear of it, and no
towed array or its simulators."""

from lamss.mission import remove, replace

from missions.component.acomms.netsim import NetsimAcomms
from missions.component.acomms.udp import UdpAcomms
from missions.component.icex_nav import IcexNav
from missions.component.sonar.passive import PassiveSonar
from missions.platform.auv.propellor.bluefin21 import SENSOR_SIM
from missions.platform.auv.propellor.bluefin21.macrura import Macrura


class MacruraIce(Macrura):
    components = remove(replace(Macrura.components, UdpAcomms, NetsimAcomms), PassiveSonar) + [IcexNav]
    subsystems = remove(Macrura.subsystems, SENSOR_SIM)
    overrides = {"subsystem.main.component.mission_manager.follow_reference.enabled": True,
                 "subsystem.main.component.auv_behaviors.inverted_dvl": True,
                 "subsystem.frontseat_sim.component.frontseat_sim.ice.track": True}
