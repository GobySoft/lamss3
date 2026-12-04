# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The Beaufort Sea around the ICEX20 ice camp: ETOPO1 bathymetry (about 2,700 m at the camp) and
the ICEX ITP empirical EOF (EEOF) sound speed set of March 2013, both from the lamss-virtual-ocean
bucket. The ice drifts at 0.015 m/s towards 186°. iNoaaBathy joins each vehicle's frontseat_sim; the topside's net_sim, which runs the
acoustic network, gets iNoaaBathy and uSVP_OceanModel for uSimModemNetwork."""

from missions.component.bathymetry import Bathymetry
from missions.component.svp_ocean_model import SvpOceanModel
from missions.environment.arctic import Arctic


class BeaufortSea(Arctic):
    params = {"bathymetry": {"kind": "netcdf", "data": "arctic/beaufort_sea/etopo1/etopo1_bedrock.nc",
                             "depth": 2700.0},
              "sound_speed": {"surface": 1437.0, "gradient": 0.016}, "currents": None,
              # the camp's drift on 2020-03-10, from cruise/icex20's uSimICEXMotion configuration
              "ice": {"drift_speed": 0.015, "drift_heading": 186},
              "ocean_model": {"kind": "EEOF", "eof_file": "arctic/beaufort_sea/eeof/eeof_itp_Mar2013.nc"}}
    components = [Bathymetry]
    subsystem = "frontseat_sim"
    subsystem_components = {"net_sim": [Bathymetry, SvpOceanModel]}
