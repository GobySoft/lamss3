# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""uSimCTD_OceanModel: the vehicle's CTD (CTD_TEMPERATURE, CTD_SALINITY, CTD_SOUND_VELOCITY) from
the environment's `ocean_model` (`kind`, `ts_file` in the lamss-virtual-ocean bucket) at the
vehicle's position. It reads NAV_DATA, so an environment places it on the platform's main subsystem
(`platform_components`)."""

from lamss.mission import Component

from missions.component.interprocess import Interprocess


class CtdOceanModel(Component):
    requires = [Interprocess]
    sim_only = True
    params = {"publish_interval": 1}
    plugs = ["uSimCTD_OceanModel.moos.j2"]
