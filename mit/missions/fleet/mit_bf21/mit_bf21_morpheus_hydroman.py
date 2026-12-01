# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The fleet with Morpheus in place of Macrura, navigating with HydroMAN 3."""

from lamss.mission import variant

from missions.fleet.mit_bf21.mit_bf21_morpheus import MitBf21Morpheus


@variant("morpheus_hydroman")
class MitBf21MorpheusHydroMAN(MitBf21Morpheus):
    pass
