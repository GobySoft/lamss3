# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""lamss_icex_optimizer: picks the transmit buoy and receive layer for `vehicle` from the virtual
ocean's predicted performance (uSimModemNetwork in `net_sim` answers its requests, through
virtual_ocean's gateway plugin). Its choices go to lamss_icex_tracker when the operator selects
automatic mode."""

from lamss.mission import Component, MissionError

from missions.component.icex_tracker import IcexTracker
from missions.component.interprocess import Interprocess


class IcexOptimizer(Component):
    requires = [Interprocess, IcexTracker]
    sim_only = True
    params = {"vehicle": None, "request_delay": 5, "request_timeout": 5}
    plugs = ["lamss_icex_optimizer.pb.cfg.j2"]

    def derived(self):
        vehicle = next((p for p in self.platform.parent.resolved_platforms
                        if p.name == self.params["vehicle"]), None)
        if vehicle is None or vehicle.params.get("modem_id") is None:
            raise MissionError(f"{self.path}: vehicle must name a platform of the fleet with a modem_id")
        return {"vehicle_modem_id": vehicle.params["modem_id"]}
