# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The fleet with Spermwhale in place of Macrura, navigating with HydroMAN 3."""

from lamss.mission import variant

from missions.fleet.mit_bf21 import MitBf21
from missions.platform.auv.hybrid.lamss_hybrid.lamss_hybrid_hydroman import overrides
from missions.platform.auv.hybrid.lamss_hybrid.spermwhale import Spermwhale
from missions.platform.auv.hybrid.lamss_hybrid.spermwhale.spermwhale_hydroman import ACTUATORS, MODEL
from missions.platform.topside.mit_topside.resolution import Resolution


@variant("spermwhale_hydroman")
class MitBf21SpermwhaleHydroMAN(MitBf21):
    platforms = [Resolution, Spermwhale(topside="resolution")]
    overrides = overrides("spermwhale", MODEL, ACTUATORS)
