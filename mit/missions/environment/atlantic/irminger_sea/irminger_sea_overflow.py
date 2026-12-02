# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Box 3 with the AR7E overflow EOF set (10 EOFs from a neural-net reordering of the AR7E and OOI
profiles, for the deep overflow water), which missions-lamss' last irminger configuration used."""

from lamss.mission import variant

from missions.environment.atlantic.irminger_sea import IrmingerSea


@variant("overflow")
class IrmingerSeaOverflow(IrmingerSea):
    params = {"ocean_model": {"eof_file": "atlantic/irminger/eeof/ar7e-neural-net.nc"}}
