# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The fleet with Spermwhale, the LAMSS XL hybrid UUV, in place of Macrura."""

from lamss.mission import variant

from missions.fleet.mit_bf21 import MitBf21
from missions.platform.auv.hybrid.lamss_hybrid.spermwhale import Spermwhale
from missions.platform.topside.mit_topside.resolution import Resolution


@variant("spermwhale")
class MitBf21Spermwhale(MitBf21):
    platforms = [Resolution, Spermwhale(topside="resolution")]
