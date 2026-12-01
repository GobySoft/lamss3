# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""A hybrid UUV, which either drives with its propellers or glides on its buoyancy, steered by
pHelmIvP (with a glide slope domain) under pLamssMissionManager."""

from missions.component.ivp import Ivp
from missions.component.mission_manager import MissionManager
from missions.platform.auv import Auv


class Hybrid(Auv):
    components = Auv.components + [MissionManager, Ivp(glideslope=[-20, 20, 401])]
