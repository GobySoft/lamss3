# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The command and control ship of an MIT cruise; its variants apply to every ship below it."""

from lamss.mission import by_mode

from missions.component.acomms.micromodem import MicromodemAcomms
from missions.component.acomms.udp import UdpAcomms
from missions.platform.topside import Topside


class MitTopside(Topside):
    params = {"modem_id": 1}
    # the ship's modem keeps GPS time for the network
    components = Topside.components + [by_mode(
        sim=UdpAcomms,
        run=MicromodemAcomms(serial_port="/dev/ttyUSB0", allowed_skew_ms=2000,
                             nvram_cfg=MicromodemAcomms.params["nvram_cfg"] + ["GPS,1", "SGP,1"]))]
