# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The ship with acomms through netsim's simulated acoustic network, which it runs in a `net_sim`
subsystem: netsim_udp, netsim_manager and uSimModemNetwork with iBellhop for the propagation. It
holds station at the cruise's gateway buoy, as the missions-lamss topside did."""

from lamss.mission import Subsystem, replace, variant

from missions.component.acomms.netsim import NetsimAcomms
from missions.component.acomms.udp import UdpAcomms
from missions.component.bellhop import Bellhop
from missions.component.health import Health
from missions.component.interprocess import Interprocess
from missions.component.logging import Logging
from missions.component.net_sim import NetSim
from missions.platform.topside import Topside
from missions.platform.topside.mit_topside import MitTopside


@variant("netsim")
class MitTopsideNetsim(MitTopside):
    components = replace(MitTopside.components, UdpAcomms,
                         NetsimAcomms(station="gateway_buoy", position={"depth": 5}))
    subsystems = Topside.subsystems + [
        Subsystem("net_sim", [Interprocess, Health, Logging, NetSim, Bellhop], mode="sim")]
