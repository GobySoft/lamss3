# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura with acomms through netsim's simulated acoustic network (run by resolution's
`net_sim`), its position from its NODE_REPORT."""

from lamss.mission import replace, variant

from missions.component.acomms.netsim import NetsimAcomms
from missions.component.acomms.udp import UdpAcomms
from missions.platform.auv.propellor.bluefin21.macrura import Macrura


@variant("netsim")
class MacruraNetsim(Macrura):
    components = replace(Macrura.components, UdpAcomms, NetsimAcomms)
