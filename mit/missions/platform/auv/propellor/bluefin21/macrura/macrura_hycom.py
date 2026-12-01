# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura with a CTD and an ADCP simulated from the environment's ocean model."""

from lamss.mission import variant

from missions.component.adcp_ocean_model import AdcpOceanModel
from missions.component.ctd_ocean_model import CtdOceanModel
from missions.platform.auv.propellor.bluefin21.macrura import Macrura


@variant("hycom")
class MacruraHycom(Macrura):
    components = Macrura.components + [CtdOceanModel, AdcpOceanModel]
