# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Ice Camp Sea Dragon, the ICEX20 topside. In simulation it runs the whole tracking range: the
ice camp and its buoys (`icex_sim`), the acoustic network (`net_sim` with iBellhop), the buoys'
modems through lamss_icex_tracker, the transmit optimizer and uSimModemRange's group velocities;
its pAcommsHandler reaches the vehicles through the tracker."""

from lamss.mission import replace

from missions.component.acomms.tracker import TrackerAcomms
from missions.component.bellhop import Bellhop
from missions.component.icex_optimizer import IcexOptimizer
from missions.component.icex_sim import IcexSim
from missions.component.icex_tracker import IcexTracker
from missions.component.interprocess import Interprocess
from missions.component.modem_range import ModemRange
from missions.component.net_sim import NetSim
from missions.platform.topside import Topside

GATEWAY_PLUGINS = ["liblamss_virtual_ocean_moos_gateway_plugin.so", "liblamss_icex_moos_gateway_plugin.so"]


class SeaDragon(Topside):
    params = {"modem_id": 1}
    components = replace(Topside.components, Interprocess, Interprocess(gateway_plugins=GATEWAY_PLUGINS)) + [
        TrackerAcomms, IcexTracker, NetSim, Bellhop, IcexSim, IcexOptimizer(vehicle="macrura"),
        ModemRange(mobile_nodes=["macrura"], modem_moorings=["h1", "h2", "h3", "h4"])]
