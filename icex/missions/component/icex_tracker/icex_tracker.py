# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""lamss_icex_tracker, the ICEX tracking range's topside: it relays the platform's acomms
(`acomms` of type `tracker`) through the ice buoys' modems, times the vehicles' transmissions
at each buoy and sends each vehicle its trilaterated position as a TrackingResult. The buoys and
the hydrohole are the cruise's `icex.buoys` and `icex.hydrohole`, which must also be in
`acomms.network`. In simulation each modem is a UDP driver to netsim_udp (`net_sim`), whose
one-way travel times the tracker reads; a modem whose `acomms.network` entry has a `netsim_network`
is on that network of net_sim's instead (the hydrohole's 25 kHz modem). `omit_hydrohole` leaves out
the hydrohole's ranges. Its Goby side needs icex's and virtual_ocean's gateway plugins in the
interprocess component's `gateway_plugins`.

Run again on a recording (`lamss mission replay --rerun tracker`) it drives no modems and takes the
buoys' receptions as recorded, from drivers of `replay_driver_type` (DRIVER_UDP for lamss3's own
simulations, DRIVER_WHOI_MICROMODEM at sea); its drawings and node reports are tagged `rerun`."""

from lamss.mission import Component, MissionError

from missions.component.interprocess import Interprocess

TRACKING_TIME_FIELDS = [{"type": "lamss.icex.TrackingResult", "field": "vehicle_tx_time", "udunits": "s"}]


class IcexTracker(Component):
    requires = [Interprocess]
    sim_only = True
    # avg_sound_speed (m/s): for paths without a group velocity from uSimModemRange, as in ICEX20
    params = {"avg_sound_speed": 1430, "two_modem_stdev": 50, "min_lbl_stdev": 5, "omit_hydrohole": True,
              "initial_selection": {"mode": "TRANSMIT_SELECTION_MANUAL", "beacon": "TRANSMIT_H1",
                                    "rx_layer": "RECEIVE_SHALLOW"},
              "replay_driver_type": "DRIVER_UDP"}
    ports = ["icex_tracker_udp", "icex_hydrohole", "icex_h1", "icex_h2", "icex_h3", "icex_h4"]
    plugs = ["lamss_icex_tracker.pb.cfg.j2"]
    # its fixes to the vehicles, its transmit selections and what it gave the buoys to transmit
    replay_outputs = ["lamss::goby::pAcommsHandler_multiplex", "icex_transmit_change_notification",
                      "icex_tracker_mm_tx"]

    def active_ports(self):
        return [] if self.mode == "replay" else self.ports

    def active_plugs(self):
        # in simulation the acomms component writes the modem ID lookup
        if self.mode == "replay" and not any(c.name == "acomms" for c in self.subsystem.components):
            return self.plugs + ["modemidlookup.txt.j2"]
        return list(self.plugs)

    def icex(self):
        cruise = self.platform.parent.parent
        icex = cruise.params.get("icex")
        if not icex or len(icex.get("buoys", [])) != 4 or "hydrohole" not in icex:
            raise MissionError(f"{self.path}: cruise {cruise.name} needs icex.hydrohole and four icex.buoys")
        network = {m["name"]: m for m in cruise.params.get("acomms", {}).get("network", [])}
        modems = [icex["hydrohole"]] + icex["buoys"]
        for m in modems:
            if m["name"] not in network:
                raise MissionError(f"{self.path}: {m['name']} is not in cruise {cruise.name}'s acomms.network")
        return [dict(m, modem_id=network[m["name"]]["modem_id"], port_name=f"icex_{m['name']}",
                     network=network[m["name"]].get("netsim_network")) for m in modems]

    def netsim_modems(self):
        net_sims = [c for p in self.platform.parent.resolved_platforms for s in p.resolved_subsystems
                    for c in s.components if c.name == "net_sim"]
        ip = net_sims[0].params["ip"] if net_sims else "127.0.0.1"
        return [{"name": m["name"], "modem_id": m["modem_id"], "ip": ip,
                 "port": self.subsystem.allocated_ports[m["port_name"]], "position": None,
                 **({"network": m["network"]} if m["network"] else {})}
                for m in self.icex()]

    def derived(self):
        vehicles = [p.params["modem_id"] for p in self.platform.parent.resolved_platforms
                    if p.params.get("topside") == self.platform.name and p.params.get("modem_id")]
        if self.mode == "replay":
            return {"modems": self.icex(), "vehicle_modem_ids": vehicles}
        net_sims = [c for p in self.platform.parent.resolved_platforms for s in p.resolved_subsystems
                    for c in s.components if c.name == "net_sim"]
        if len(net_sims) != 1:
            raise MissionError(f"{self.path}: needs exactly one net_sim component in the fleet")
        net_sim = net_sims[0]
        ports = net_sim.subsystem.allocated_ports
        for m in self.icex():
            if m["network"] and m["network"] not in net_sim.params["networks"]:
                raise MissionError(f"{self.path}: {m['name']}'s netsim_network {m['network']!r} is not one of "
                                   f"{net_sim.path}'s networks {net_sim.params['networks']}")
        modems = [dict(m, netsim_port=ports[f"netsim_udp_{m['network']}" if m["network"] else "netsim_udp"])
                  for m in self.icex()]
        return {"modems": modems, "vehicle_modem_ids": vehicles, "netsim": {"ip": net_sim.params["ip"]}}
