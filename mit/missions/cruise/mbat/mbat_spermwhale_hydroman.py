# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The mbat cruise with Spermwhale (modem 5) in Macrura's place and acomms slot, navigating with HydroMAN 3."""

from lamss.mission import variant

from missions.cruise.mbat import Mbat
from missions.cruise.mbat.mbat_spermwhale import MbatSpermwhale


@variant("spermwhale_hydroman")
class MbatSpermwhaleHydroMAN(Mbat):
    overrides = MbatSpermwhale.overrides
