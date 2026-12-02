# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The Irminger Sea, NRL's box 3: ETOPO1 bathymetry from the lamss-virtual-ocean bucket, with the
grid's depth at the cruise datum for the acoustics, the old cruise's linear sound speed profile, and
uSVP_OceanModel's profiles from the old cruise's empirical EOFs (EEOF) for the box. Its simulators
join each platform's frontseat_sim subsystem."""

from missions.component.bathymetry import Bathymetry
from missions.component.svp_ocean_model import SvpOceanModel
from missions.environment.atlantic import Atlantic


class IrmingerSea(Atlantic):
    params = {"bathymetry": {"kind": "netcdf", "data": "atlantic/irminger/etopo1/etopo1_bedrock_box3.nc",
                             "depth": 4239.0},
              "sound_speed": {"surface": 1480.0, "gradient": 0.016}, "currents": None, "ice": None,
              "ocean_model": {"kind": "EEOF", "eof_file": "atlantic/irminger/eeof/eeof-irminger-box3.nc"}}
    components = [Bathymetry, SvpOceanModel]
    subsystem = "frontseat_sim"
