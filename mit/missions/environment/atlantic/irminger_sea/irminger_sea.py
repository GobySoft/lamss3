# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The Irminger Sea, NRL's box 3: ETOPO1 bathymetry from the lamss-virtual-ocean bucket and the old
cruise's linear sound speed profile over 2785 m of water. Its simulators join each platform's
frontseat_sim subsystem."""

from missions.component.bathymetry import Bathymetry
from missions.environment.atlantic import Atlantic


class IrmingerSea(Atlantic):
    params = {"bathymetry": {"kind": "netcdf", "data": "atlantic/irminger/etopo1/etopo1_bedrock_box3.nc",
                             "depth": 2785.0},
              "sound_speed": {"surface": 1480.0, "gradient": 0.016}, "currents": None, "ice": None,
              "ocean_model": None}
    components = [Bathymetry]
    subsystem = "frontseat_sim"
