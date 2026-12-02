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
             "avoid_obstacles", "avoid_collision", "auv_safety", "misc")


class AuvBehaviors(Component):
    requires = [Ivp]
    # `glider` adds BHV_GlideSlopeSpeed, which glides a hybrid UUV in a YOYO deploy; `glide` is
    # from the MBAT cruise's YOYO deploy and the LAMSS hybrids' glide polars
    # `inverted_dvl`: NAV_ALTITUDE is the range up to the ice, which the altitude behaviours keep clear
    params = {"glider": False, "inverted_dvl": False,
              "glide": {"min_depth": 2, "max_depth": 20, "min_altitude": 5, "slopes": [-11, -9.3, 13.5, 20],
                        "speeds": [0.7, 0.6, 0.8, 0.9], "utilities": [95, 100, 100, 90]}}
    plugs = [f"bhv_{b}.bhv.j2" for b in BEHAVIORS]
