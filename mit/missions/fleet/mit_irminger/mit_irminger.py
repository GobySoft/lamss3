# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura commanded from R/V Pelagia."""

from lamss.mission import Fleet

from missions.platform.auv.propellor.bluefin21.macrura import Macrura
from missions.platform.topside.mit_topside.pelagia import Pelagia


class MitIrminger(Fleet):
    platforms = [Pelagia, Macrura(topside="pelagia")]
