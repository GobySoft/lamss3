# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Morpheus, the LAMSS micro hybrid UUV: a 0.9 m hull with a propeller, rudders, elevators, wings
and fore and aft trim tanks."""

from pathlib import Path

from missions.platform.auv.hybrid.lamss_hybrid import LamssHybrid, vehicle


class Morpheus(LamssHybrid):
    params = {"modem_id": 6, "hybrid": vehicle(Path(__file__).parent)}
