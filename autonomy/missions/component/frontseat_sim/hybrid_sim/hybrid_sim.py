# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""A hybrid UUV, propelled or gliding: uSimUnderseaVehicle_Vlamss dynamics, pControlEngine_Vlamss
and pActuatorMap_HybridUUV as its autopilot, pFrontSeatData and pEchoVar giving them its state as
NAV_*. The platform's `hybrid` param holds the vehicle: `sim` (hull and actuators), `actuator_map`
and `control` (per-mode gains), each the body of that app's ProcessConfig."""

from lamss.mission import MissionError

from missions.component.frontseat_sim import FrontseatSim


class HybridFrontseatSim(FrontseatSim):
    params = {"dvl_range": {"min": 0.5, "max": 200}}
    plugs = ["uSimUnderseaVehicle_Vlamss.moos.j2", "pControlEngine_Vlamss.moos.j2",
             "pActuatorMap_HybridUUV.moos.j2", "pFrontSeatData.moos.j2", "pEchoVar.moos.j2"]

    def derived(self):
        vehicle = self.platform.params.get("hybrid") or {}
        missing = [key for key in ("sim", "actuator_map", "control") if not vehicle.get(key)]
        if missing:
            raise MissionError(f"{self.path}: platform {self.platform.name} sets no hybrid {', '.join(missing)}")
        return {}
