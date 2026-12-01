# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Massachusetts Bay with three days of the HYCOM model from December 2018 (temperature, salinity
and currents), from the lamss-virtual-ocean bucket; every AUV in it gets a CTD and an ADCP that
sample the model."""

from lamss.mission import variant

from missions.component.adcp_ocean_model import AdcpOceanModel
from missions.component.ctd_ocean_model import CtdOceanModel
from missions.environment.atlantic.mass_bay import MassBay


@variant("hycom")
class MassBayHycom(MassBay):
    params = {"ocean_model": {"kind": "HYCOM", "ts_file": "atlantic/mass_bay/hycom/mbat-box-dec2018-3days.nc",
                              "uv_file": "atlantic/mass_bay/hycom/mbat-dec2018-3days-uv.nc"}}
    platform_components = {"auv": [CtdOceanModel, AdcpOceanModel]}
