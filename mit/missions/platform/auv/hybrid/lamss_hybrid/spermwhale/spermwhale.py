# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Spermwhale, the LAMSS XL hybrid UUV: a 24 m hull with twin thrusters, rudders, canards, wings,
four trim tanks and a main ballast tank."""

from pathlib import Path

from lamss.mission import replace

from missions.component.acomms.micromodem import MicromodemAcomms
from missions.platform.auv.hybrid.lamss_hybrid import LamssHybrid, vehicle


class Spermwhale(LamssHybrid):
    params = {"modem_id": 5, "hybrid": vehicle(Path(__file__).parent)}
    components = replace(LamssHybrid.components, MicromodemAcomms, MicromodemAcomms(serial_port="/dev/ttyS1"))
