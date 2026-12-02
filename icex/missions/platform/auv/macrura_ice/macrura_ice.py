# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura under the ice for ICEX20: acomms through netsim to the camp's tracking range, and no
towed array or its simulators."""

from lamss.mission import remove, replace

from missions.component.acomms.netsim import NetsimAcomms
from missions.component.acomms.udp import UdpAcomms
from missions.component.sonar.passive import PassiveSonar
from missions.platform.auv.propellor.bluefin21 import SENSOR_SIM
from missions.platform.auv.propellor.bluefin21.macrura import Macrura


class MacruraIce(Macrura):
    components = remove(replace(Macrura.components, UdpAcomms, NetsimAcomms), PassiveSonar)
    subsystems = remove(Macrura.subsystems, SENSOR_SIM)
