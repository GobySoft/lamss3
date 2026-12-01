# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Resolution with acomms through netsim's simulated acoustic network, which it runs in a `net_sim`
subsystem: netsim_udp, netsim_manager and uSimModemNetwork with iBellhop for the propagation. It
holds station at the gateway buoy, as the missions-lamss topside did."""

from lamss.mission import Subsystem, replace, variant

from missions.component.acomms.netsim import NetsimAcomms
from missions.component.acomms.udp import UdpAcomms
from missions.component.bellhop import Bellhop
from missions.component.health import Health
from missions.component.interprocess import Interprocess
from missions.component.logging import Logging
from missions.component.net_sim import NetSim
from missions.platform.topside import Topside
from missions.platform.topside.resolution import Resolution


@variant("netsim")
class ResolutionNetsim(Resolution):
    components = replace(Resolution.components, UdpAcomms,
                         NetsimAcomms(position={"x": 0, "y": -800, "depth": 5}))
    subsystems = Topside.subsystems + [
        Subsystem("net_sim", [Interprocess, Health, Logging, NetSim, Bellhop], mode="sim")]
