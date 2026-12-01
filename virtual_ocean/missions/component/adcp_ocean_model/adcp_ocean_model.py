# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""uSimADCP_OceanModel: the vehicle's ADCP (ADCP_CURRENT_X/Y, ADCP_PROFILE) from the environment's
`ocean_model` (`kind`, `uv_file` in the lamss-virtual-ocean bucket) at the vehicle's position. It
reads NAV_DATA, so an environment places it on the platform's main subsystem (`platform_components`)."""

from lamss.mission import Component

from missions.component.interprocess import Interprocess


class AdcpOceanModel(Component):
    requires = [Interprocess]
    sim_only = True
    params = {"publish_interval": 2, "altitudes": 1, "altitude_increment": 1, "minimum_altitude": 0}
    plugs = ["uSimADCP_OceanModel.moos.j2"]
