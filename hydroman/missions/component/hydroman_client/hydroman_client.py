# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""iHydroMAN_LAMSS: the vehicle's side of HydroMAN, sending the frontseat's sensor data to the
platform's HydroMAN subsystem and publishing its solution as HYDROMAN_NAV_DATA. For a hybrid UUV,
`hybrid_actuators` ("<id>:<rpm|angle|mass>[:<mode id>], ...") names the actuators of its
ACTUATOR_DATA that HydroMAN's model has (in that mode only, when one is given), and GLIDER_MODE switches HydroMAN between the propelled and gliding modes."""

from lamss.mission import Component, MissionError

from missions.component.interprocess import Interprocess


class HydroMANClient(Component):
    requires = [Interprocess]
    params = {"gateway_address": "127.0.0.1", "gateway_port": None, "main_propeller_actuator_id": 1,
              "hybrid_actuators": None, "propelled_mode_id": 1, "glider_mode_id": 2}
    plugs = ["iHydroMAN_LAMSS.moos.j2"]

    def derived(self):
        port = self.params["gateway_port"]
        if port is None:
            serving = [s for s in self.platform.resolved_subsystems if "gateway" in s.allocated_ports
                       and any(c.name == "hydroman" for c in s.components)]
            if not serving:
                raise MissionError(f"{self.path}: set gateway_port (no subsystem of "
                                   f"{self.platform.name} runs hydroman)")
            port = serving[0].allocated_ports["gateway"]
        return {"gateway_port": port}
