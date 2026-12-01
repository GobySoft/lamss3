# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The mbat cruise with Morpheus (modem 6) in Macrura's place and acomms slot, navigating with HydroMAN 3."""

from lamss.mission import variant

from missions.cruise.mbat import Mbat
from missions.cruise.mbat.mbat_morpheus import MbatMorpheus


@variant("morpheus_hydroman")
class MbatMorpheusHydroMAN(Mbat):
    overrides = MbatMorpheus.overrides
