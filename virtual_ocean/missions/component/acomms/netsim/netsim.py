# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Acomms through netsim's simulated acoustic network (the `net_sim` component, on one platform of
the fleet): pAcommsHandler's UDP driver sends every packet to netsim_udp, which delivers it to the
other modems after the travel time, if it arrives. iNetSimManager reports the platform's position
to netsim_manager: its frontseat's, where the vehicle really is, or else its NODE_REPORT; a platform
without either, such as a ship holding station, sets
its `position` (x, y, depth) instead, or takes x and y from the cruise parameter `station` names
(such as `gateway_buoy`). Simulation only.

`listen` adds listen-only modems on the net_sim's further networks, each {network, modem_id}: a
listen driver for pAcommsHandler, with an iNetSimManager of its own. With `swap_on_reset`,
ACOMMS_DRIVER_RESET moves pAcommsHandler's listen driver to primary and swaps the two drivers' modem
IDs, so each listen modem also takes packets for the platform's modem ID."""

from lamss.mission import MissionError, Plug

from missions.component.acomms import Acomms


class NetsimAcomms(Acomms):
    params = {"ip": "127.0.0.1", "position": {"x": None, "y": None, "depth": None}, "station": None,
              "listen": [], "swap_on_reset": False}
    ports = ["acomms"]
    plugs = Acomms.plugs + ["iNetSimManager.moos.j2"]

    def position(self):
        position = dict(self.params["position"])
        station = self.params["station"]
        if station:
            cruise = self.platform.parent.parent
            if station not in cruise.params:
                raise MissionError(f"{self.path}: station '{station}' is not a parameter of cruise {cruise.name}")
            position.update(x=cruise.params[station]["x"], y=cruise.params[station]["y"])
        return position

    def stationary(self):
        return self.position()["x"] is not None

    def active_ports(self):
        return list(self.ports) + [f"acomms_{listen['network']}" for listen in self.params["listen"]]

    def active_plugs(self):
        if self.stationary():
            return [p for p in self.plugs if p != "iNetSimManager.moos.j2"]
        return list(self.plugs) + [
            Plug("iNetSimManager.moos.j2", f"iNetSimManager_{listen['network']}", {"modem_id": listen["modem_id"]})
            for listen in self.params["listen"]]

    def listen_modems(self):
        """The listen modems, each with its port and the IDs it also answers to."""
        aliases = [self.platform.params["modem_id"]] if self.params["swap_on_reset"] else []
        return [{"network": listen["network"], "modem_id": listen["modem_id"], "aliases": aliases,
                 "port": self.subsystem.allocated_ports[f"acomms_{listen['network']}"]}
                for listen in self.params["listen"]]

    def derived(self):
        out = super().derived()
        if self.mode != "sim":
            raise MissionError(f"{self.path}: netsim acomms exist only in simulation")
        net_sims = [c for p in self.platform.parent.resolved_platforms for s in p.resolved_subsystems
                    for c in s.components if c.name == "net_sim"]
        if len(net_sims) != 1:
            raise MissionError(f"{self.path}: netsim acomms needs exactly one net_sim component in the "
                               f"fleet, not {len(net_sims)}")
        if not self.stationary() and not any(
                c.name == "node_report" for c in self.subsystem.components):
            raise MissionError(f"{self.path}: needs node_report in {self.subsystem.name} for its "
                               "position, or a fixed `position`")
        net_sim = net_sims[0]
        ports = net_sim.subsystem.allocated_ports
        if self.params["swap_on_reset"] and not self.params["listen"]:
            raise MissionError(f"{self.path}: swap_on_reset needs a listen modem")
        listen = self.listen_modems()
        for modem in listen:
            if modem["network"] not in net_sim.params["networks"]:
                raise MissionError(f"{self.path}: listen network {modem['network']!r} is not one of "
                                   f"{net_sim.path}'s networks {net_sim.params['networks']}")
            modem["udp_port"] = ports[f"netsim_udp_{modem['network']}"]
        return {**out, "netsim": {"ip": net_sim.params["ip"], "udp_port": ports["netsim_udp"],
                                  "manager_port": ports["netsim_manager"]}, "listen_drivers": listen}
