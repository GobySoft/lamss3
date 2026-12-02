# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Box 1, where R/V Pelagia's July 2015 transect ran, with the EOFs from that transect."""

from lamss.mission import variant

from missions.environment.atlantic.irminger_sea import IrmingerSea


@variant("box1")
class IrmingerSeaBox1(IrmingerSea):
    params = {"bathymetry": {"data": "atlantic/irminger/etopo1/etopo1_bedrock_box1.nc", "depth": 2992.0},
              "ocean_model": {"eof_file": "atlantic/irminger/eeof/eeof_irminger_jul2015.nc"}}
