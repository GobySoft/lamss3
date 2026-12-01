# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura sending its small_uVis and BTR plots to its topside's Display Center (gui toolbox)."""

from lamss.mission import variant

from missions.platform.auv.propellor.bluefin21.macrura import Macrura


@variant("displays")
class MacruraDisplays(Macrura):
    # by name, so that mit does not need gui unless this variant is used
    sim_components = Macrura.sim_components + ["displays"]
