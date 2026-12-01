# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The Irminger cruise in box 1, around R/V Pelagia's July 2015 transect."""

from lamss.mission import variant

from missions.cruise.irminger import Irminger


@variant("box1")
class IrmingerBox1(Irminger):
    params = {"datum": {"lat": 60.0, "lon": -38.0}}
