# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""A Bluefin 21: uMVS_Bluefin dynamics, pMarinePID as its autopilot, and iBackSeatServer serving the
Huxley protocol to iFrontSeat_bluefin on the platform's main subsystem. pEchoVar gives pMarinePID
uMVS_Bluefin's FRONTSEAT_* state as NAV_*. With `ice.track` iBackSeatServer gives the altitude as the
range up to rough ice of `ice.thickness` instead of down to the bottom."""

from lamss.mission import Process

from missions.component.frontseat_sim import FrontseatSim


class BluefinFrontseatSim(FrontseatSim):
    params = {"launch": {"x": 0, "y": 0, "depth": 0, "heading": 15},
              "ice": {"track": False, "thickness": 2, "roughness_mean": 1, "roughness_stdev": 0.25}}
    ports = ["backseat"]
    plugs = ["uMVS_Bluefin.moos.j2", "pMarinePID.moos.j2", "iBackSeatServer.moos.j2", "pEchoVar.moos.j2"]
