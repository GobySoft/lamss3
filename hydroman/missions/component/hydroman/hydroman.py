# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""HydroMAN 3, the hydrodynamic model-aided navigation engine: iHydroMAN_Gateway serves the
vehicle's iHydroMAN_LAMSS over TCP, and the pHM_* apps fuse its sensor data with the vehicle's
hydrodynamic model. It runs in a subsystem of its own, as it needs its own MOOSDB. The platform
gives its model as `model`: pHM_BasicModel's add_param_* and speed-limit lines."""

from lamss.mission import Component, MissionError

from missions.component.interprocess import Interprocess


class HydroMAN(Component):
    requires = [Interprocess]
    ports = ["gateway"]
    params = {"model": None, "client_address": "127.0.0.1", "ice_tracking": False,
              "ekf_reset_drift": 15}
    plugs = ["iHydroMAN_Gateway.moos.j2", "pHM_BasicModel.moos.j2", "pHM_ModelCalibrator.moos.j2",
             "pHM_LBLProcessor.moos.j2", "pHM_DVLProcessor.moos.j2", "pHM_SensorFusion.moos.j2",
             "pHM_Manager.moos.j2"]

    def derived(self):
        if not self.params["model"]:
            raise MissionError(f"{self.path}: set model, the vehicle's hydrodynamic model")
        return {}
