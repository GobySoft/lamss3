# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""MIT's AUV behavior set for pHelmIvP, its modes driven by pLamssMissionManager: .bhv plugs named
after the missions-lamss auv_plugs they come from."""

from lamss.mission import Component

from missions.component.ivp import Ivp

BEHAVIORS = ("initialize", "modes", "surface", "deploy_return", "deploy_transit", "deploy_stationkeep",
             "deploy_racetrack", "deploy_loiter", "deploy_zigzag", "deploy_depth", "deploy_trail",
             "deploy_acommsdepth", "descent", "deploy_bottoming", "prosecute_search",
             "prosecute_ambiguous", "drifting", "abort", "prosecute_tracking", "ops_safety",
             "avoid_obstacles", "avoid_collision", "auv_safety", "array_safety", "misc")


class AuvBehaviors(Component):
    requires = [Ivp]
    plugs = [f"bhv_{b}.bhv.j2" for b in BEHAVIORS]
