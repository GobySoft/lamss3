# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The ICEX20 fleet: Macrura, tracked and commanded from Ice Camp Sea Dragon."""

from lamss.mission import Fleet

from missions.platform.auv.macrura_ice import MacruraIce
from missions.platform.topside.sea_dragon import SeaDragon


class IcexCamp(Fleet):
    platforms = [SeaDragon, MacruraIce("macrura", topside="sea_dragon")]
