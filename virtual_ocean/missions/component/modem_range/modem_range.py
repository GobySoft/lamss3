# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""uSimModemRange: the acoustic group velocity on each path from a vehicle (`mobile_nodes`) to a modem
mooring (`modem_moorings`), from the impulse responses uSimModemNetwork (`net_sim`, in the same
subsystem) gives it, published as TRANSMISSION_GRP_VEL for a tracker to turn travel times into
ranges. Nodes are named as platforms or entries of the cruise's `acomms.network`, and passed on as
the modem IDs uSimModemNetwork knows them by. Its Goby side needs virtual_ocean's gateway plugin in the interprocess component's
`gateway_plugins`."""

from lamss.mission import Component, MissionError

from missions.component.interprocess import Interprocess
from missions.component.net_sim import NetSim


class ModemRange(Component):
    requires = [Interprocess, NetSim]
    sim_only = True
    params = {"mobile_nodes": [], "modem_moorings": [], "default_group_speed": 1440.0,
              "sound_speed_std": 0.5}
    plugs = ["uSimModemRange.moos.j2"]

    def derived(self):
        if not self.params["mobile_nodes"] or not self.params["modem_moorings"]:
            raise MissionError(f"{self.path}: needs mobile_nodes and modem_moorings")
        cruise = self.platform.parent.parent
        ids = {p.name: p.params.get("modem_id") for p in self.platform.parent.resolved_platforms}
        ids.update((m["name"], m["modem_id"]) for m in cruise.params.get("acomms", {}).get("network", []))

        def modem_ids(names):
            missing = [n for n in names if ids.get(n) is None]
            if missing:
                raise MissionError(f"{self.path}: no modem_id for {', '.join(missing)}")
            return [str(ids[n]) for n in names]

        return {"mobile_ids": modem_ids(self.params["mobile_nodes"]),
                "mooring_ids": modem_ids(self.params["modem_moorings"])}
