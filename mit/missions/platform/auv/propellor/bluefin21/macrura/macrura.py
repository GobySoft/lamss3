# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura, an MIT Bluefin 21."""

from lamss.mission import replace

from missions.component.acomms.micromodem import MicromodemAcomms
from missions.platform.auv.propellor.bluefin21 import Bluefin21


class Macrura(Bluefin21):
    params = {"modem_id": 4}
    components = replace(Bluefin21.components, MicromodemAcomms, MicromodemAcomms(serial_port="/dev/ttyUSB3"))
