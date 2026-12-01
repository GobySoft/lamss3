# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The command and control ship of an MIT cruise; its variants apply to every ship below it."""

from missions.component.acomms.udp import UdpAcomms
from missions.platform.topside import Topside


class MitTopside(Topside):
    params = {"modem_id": 1}
    components = Topside.components + [UdpAcomms]
