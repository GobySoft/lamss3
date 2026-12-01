# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The fleet with Morpheus in place of Macrura, navigating with HydroMAN 3."""

from lamss.mission import variant

from missions.fleet.mit_bf21 import MitBf21
from missions.platform.auv.hybrid.lamss_hybrid.lamss_hybrid_hydroman import overrides
from missions.platform.auv.hybrid.lamss_hybrid.morpheus import Morpheus
from missions.platform.auv.hybrid.lamss_hybrid.morpheus.morpheus_hydroman import ACTUATORS, MODEL
from missions.platform.topside.mit_topside.resolution import Resolution


@variant("morpheus_hydroman")
class MitBf21MorpheusHydroMAN(MitBf21):
    platforms = [Resolution, Morpheus(topside="resolution")]
    overrides = overrides("morpheus", MODEL, ACTUATORS)
