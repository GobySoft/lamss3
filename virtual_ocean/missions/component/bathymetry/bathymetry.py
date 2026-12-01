# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""iNoaaBathy: the water depth under the vehicle, from the environment's NetCDF bathymetry grid:
`environment.bathymetry.data`, a file in the lamss-virtual-ocean bucket, or else
`environment.bathymetry.file`, relative to `environment.data_dir`."""

from lamss.mission import Component

from missions.component.interprocess import Interprocess


class Bathymetry(Component):
    requires = [Interprocess]
    sim_only = True
    params = {"publish_interval": 5}
    plugs = ["iNoaaBathy.moos.j2"]
