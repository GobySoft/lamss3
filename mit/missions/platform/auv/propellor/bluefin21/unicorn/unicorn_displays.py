# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Unicorn sending its small_uVis and BTR plots to its topside's Display Center (gui toolbox)."""

from lamss.mission import variant

from missions.platform.auv.propellor.bluefin21.unicorn import Unicorn


@variant("displays")
class UnicornDisplays(Unicorn):
    # by name, so that mit does not need gui unless this variant is used
    sim_components = Unicorn.sim_components + ["displays"]
