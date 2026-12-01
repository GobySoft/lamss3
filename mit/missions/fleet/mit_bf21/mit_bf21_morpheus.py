# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The fleet with Morpheus, the LAMSS micro hybrid UUV, in place of Macrura."""

from lamss.mission import variant

from missions.fleet.mit_bf21 import MitBf21
from missions.platform.auv.hybrid.lamss_hybrid.morpheus import Morpheus
from missions.platform.topside.mit_topside.resolution import Resolution


@variant("morpheus")
class MitBf21Morpheus(MitBf21):
    platforms = [Resolution, Morpheus(topside="resolution")]
