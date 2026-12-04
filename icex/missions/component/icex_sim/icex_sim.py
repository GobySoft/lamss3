# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The simulated ice camp: uSimICEXMotion drifts the camp (the platform) with the environment's
`ice` (`drift_speed`, `drift_heading`), turns it at `rotation_rate`, and moves the
cruise's `icex.buoys` with it, or on floes of their own, and an iNetSimManager per modem (each buoy
and the hydrohole, whose position lamss_icex_tracker reports) tells netsim_manager (`net_sim`) where
it is."""

from lamss.mission import Component, MissionError, Process

from missions.component.icex_tracker import IcexTracker
from missions.component.interprocess import Interprocess


class IcexSim(Component):
    requires = [Interprocess, IcexTracker]
    sim_only = True
    # degrees/s, clockwise
    params = {"rotation_rate": 0.0}
    plugs = ["uSimICEXMotion.moos.j2", "iNetSimManager_icex.moos.j2"]

    def derived(self):
        net_sims = [c for p in self.platform.parent.resolved_platforms for s in p.resolved_subsystems
                    for c in s.components if c.name == "net_sim"]
        if len(net_sims) != 1:
            raise MissionError(f"{self.path}: needs exactly one net_sim component in the fleet")
        net_sim = net_sims[0]
        ice = self.platform.parent.parent.resolved_environment.params.get("ice") or {}
        return {"drift_speed": ice.get("drift_speed", 0), "drift_heading": ice.get("drift_heading", 0),
                "netsim": {"ip": net_sim.params["ip"],
                           "manager_port": net_sim.subsystem.allocated_ports["netsim_manager"]}}

    def active_processes(self):
        modems = [c for c in self.subsystem.components if c.name == "icex_tracker"][0].icex()
        return [Process("uSimICEXMotion", "uSimICEXMotion {{ files.moos }}")] + [
            Process(f"iNetSimManager_{m['name']}", f"iNetSimManager {{{{ files.moos }}}} iNetSimManager_{m['name']}")
            for m in modems]
