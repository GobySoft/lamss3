# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""uSimDVL: bottom-track DVL velocities from uMVS_Bluefin's body velocities, as HYDROMAN_SIM_DVL_*,
which iBackSeatServer sends to the backseat as $BFDVL."""

from lamss.mission import Component

from missions.component.interprocess import Interprocess


class DvlSim(Component):
    requires = [Interprocess]
    sim_only = True
    params = {"period": 0.1, "stdev": 0.005, "bias": 0.002}
    plugs = ["uSimDVL.moos.j2"]
