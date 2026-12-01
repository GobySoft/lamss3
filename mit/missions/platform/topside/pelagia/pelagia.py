# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""R/V Pelagia, the command and control ship of the Irminger Sea cruises."""

from missions.component.acomms.udp import UdpAcomms
from missions.platform.topside import Topside


class Pelagia(Topside):
    params = {"modem_id": 1}
    components = Topside.components + [UdpAcomms]
