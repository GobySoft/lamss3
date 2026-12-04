# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""netsim's software acoustic network: netsim_udp relays the fleet's `netsim` acomms packets,
delayed by the travel time and kept or dropped as netsim_manager's impulse responses say.
netsim_manager takes the modems' positions (from each platform's iNetSimManager) and passes them and
the impulse requests to this subsystem's MOOSDB through netsim_goby_moos_gateway, where
uSimModemNetwork answers from iBellhop's eigenrays (the `bellhop` component). A component whose
modems are not its platform's (such as a tracker driving buoy modems) lists them in
`netsim_modems()`, each as {name, modem_id, ip, port, position} with position None when an
iNetSimManager reports it.

`networks` names further networks, such as a second frequency band, each relayed by a netsim_udp of
its own (`netsim_udp_<network>`) so that a modem hears only the modems on its network. A modem joins
one with a `network` key (a `netsim` platform's `listen` modems, a component's `netsim_modems()`)
and, with `aliases`, also takes packets for those IDs at its endpoint. Every network shares
netsim_manager and uSimModemNetwork's propagation at `frequency`, so each modem ID may be on one
network only."""

from lamss.mission import Component, MissionError, Plug, Process

from missions.component.acomms.netsim import NetsimAcomms
from missions.component.bellhop import Bellhop
from missions.component.interprocess import Interprocess

PACKET_SUCCESS = ("ALL_PACKETS_SUCCEED", "RANGE_TABLE")


class NetSim(Component):
    requires = [Interprocess, Bellhop]
    sim_only = True
    # range_table: [{range, probability}], used by RANGE_TABLE; extent: degrees around the datum
    # within which netsim_manager accepts positions
    params = {"ip": "127.0.0.1", "packet_success": "ALL_PACKETS_SUCCEED", "range_table": [],
              "frequency": 10000, "bandwidth": 2000, "max_bounces": 1, "extent": 1.0, "networks": []}
    ports = ["netsim_udp", "netsim_manager"]
    plugs = ["netsim_manager.pb.cfg.j2", "netsim_udp.pb.cfg.j2", "netsim_goby_moos_gateway.pb.cfg.j2",
             "uSimModemNetwork.moos.j2", "uTimerScript.moos.j2", "modemidlookup.txt.j2"]
    processes = [Process("netsim_goby_moos_gateway",
                         "netsim_goby_moos_gateway netsim_goby_moos_gateway.pb.cfg netsim_goby_moos_gateway",
                         health=True)]

    def modems(self):
        """Every platform with `netsim` acomms, in fleet order."""
        out = []
        for platform in self.platform.parent.resolved_platforms:
            for subsystem in platform.resolved_subsystems:
                for c in subsystem.components:
                    if isinstance(c, NetsimAcomms):
                        out.append((platform, subsystem, c))
        return out

    def other_modems(self):
        """The modems that components drive for platforms other than their own, in fleet order."""
        return [m for platform in self.platform.parent.resolved_platforms
                for subsystem in platform.resolved_subsystems for c in subsystem.components
                if hasattr(c, "netsim_modems") for m in c.netsim_modems()]

    def active_ports(self):
        return list(self.ports) + [f"netsim_udp_{n}" for n in self.params["networks"]]

    def active_plugs(self):
        stationary = (any(c.stationary() for _, _, c in self.modems())
                      or any(m["position"] for m in self.other_modems()))
        # an acomms component in the same subsystem writes the same lookup
        has_acomms = any(c.name == "acomms" for c in self.subsystem.components)
        return [p for p in self.plugs if (stationary or p != "uTimerScript.moos.j2")
                and not (has_acomms and p == "modemidlookup.txt.j2")] + [
            Plug("netsim_udp.pb.cfg.j2", f"netsim_udp_{n}", {"network": n}) for n in self.params["networks"]]

    def all_modems(self):
        """Every modem on every network, each with its `network` (None for the first)."""
        out = []
        for p, s, c in self.modems():
            position = c.position() if c.stationary() else None
            out.append({"name": p.name, "modem_id": p.params["modem_id"], "ip": c.params["ip"],
                        "port": s.allocated_ports["acomms"], "position": position})
            for listen in c.listen_modems():
                out.append({"name": f"{p.name}_{listen['network']}", "modem_id": listen["modem_id"],
                            "ip": c.params["ip"], "port": listen["port"], "position": position,
                            "network": listen["network"], "aliases": listen["aliases"]})
        return out + self.other_modems()

    def derived(self):
        if self.params["packet_success"] not in PACKET_SUCCESS:
            raise MissionError(f"{self.path}: packet_success must be one of {PACKET_SUCCESS}")
        if self.params["packet_success"] == "RANGE_TABLE" and len(self.params["range_table"]) < 2:
            raise MissionError(f"{self.path}: RANGE_TABLE needs at least two range_table entries")
        datum = self.platform.parent.parent.params["datum"]
        extent = self.params["extent"]
        modems = self.all_modems()
        if not modems:
            raise MissionError(f"{self.path}: no platform has netsim acomms")
        networks = {n: [] for n in self.params["networks"]}
        names, network_of = {}, {}
        for m in modems:
            network = m.get("network")
            if network is not None and network not in networks:
                raise MissionError(f"{self.path}: modem {m['name']} is on network {network!r}, which is not "
                                   f"in networks {self.params['networks']}")
            for modem_id in [m["modem_id"]] + m.get("aliases", []):
                if names.setdefault((network, modem_id), m["name"]) != m["name"]:
                    raise MissionError(f"{self.path}: {m['name']} and {names[network, modem_id]} both have "
                                       f"modem ID {modem_id}")
            # each netsim_udp takes every impulse response and must know both of its modems
            if network_of.setdefault(m["modem_id"], network) != network:
                raise MissionError(f"{self.path}: modem ID {m['modem_id']} is on two networks")
            if network is not None:
                networks[network].append(m)
        # netsim_goby_moos_gateway takes its environment id from the last digit of the MOOSDB port
        return {"environment_id": self.subsystem.allocated_ports["moosdb"] % 10,
                "bounds": {"lat_min": datum["lat"] - extent, "lat_max": datum["lat"] + extent,
                           "lon_min": datum["lon"] - extent, "lon_max": datum["lon"] + extent},
                "modems": [m for m in modems if m.get("network") is None],
                "networks": {n: {"udp_port": self.subsystem.allocated_ports[f"netsim_udp_{n}"], "modems": ms}
                             for n, ms in networks.items()},
                "all_modems": [dict(m) for m in modems]}
