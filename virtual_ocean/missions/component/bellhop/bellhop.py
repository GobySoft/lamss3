# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""iBellhop (netsim-apps): BELLHOP ray traces on request (BELLHOP_REQUEST, e.g. from
uSimPassiveSonar's ray acoustics), in the environment's sound speed profile and depth over a
half-space bottom."""

from lamss.mission import Component

from missions.component.interprocess import Interprocess


class Bellhop(Component):
    requires = [Interprocess]
    sim_only = True
    params = {"frequency": 1000, "profile_samples": 11,
              "bottom": {"sound_speed": 1700, "shear_speed": 200, "density": 2.0,
                         "attenuation_db_per_wavelength": 0.5}}
    plugs = ["iBellhop.moos.j2"]
