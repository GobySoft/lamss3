# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""pAcommsHandler, sending the cruise's acomms messages (`cruise.acomms.messages`) in a fixed MAC cycle:
one slot per platform with acomms, in fleet order, `cruise.acomms.slot.seconds` long at the rate
`cruise.acomms.slot.rate` gives its platform type. A platform with a `topside` sends to it, any other
broadcasts. `cruise.acomms.slots` lists the slots instead. Each implementation provides its driver in
`acomms_driver.pb.cfg.j2`, and any listen-only drivers in `acomms_listen_drivers.pb.cfg.j2`."""

from lamss.mission import Component, MissionError

from missions.component.interprocess import Interprocess


class Acomms(Component):
    requires = [Interprocess]
    plugs = ["pAcommsHandler.moos.j2", "modemidlookup.txt.j2"]

    def derived(self):
        if self.platform.params.get("modem_id") is None:
            raise MissionError(f"{self.path}: the platform needs a modem_id")
        return {"slots": self.slots()}

    def slots(self):
        acomms = self.platform.parent.parent.params.get("acomms", {})
        if acomms.get("slots") is not None:
            return acomms["slots"]
        slot = acomms.get("slot", {})
        platforms = [p for p in self.platform.parent.resolved_platforms
                     if any(c.name == "acomms" for s in p.resolved_subsystems for c in s.components)]
        modem_ids = {p.name: p.params["modem_id"] for p in platforms}
        out = []
        for p in platforms:
            topside = p.params.get("topside")
            if topside is not None and topside not in modem_ids:
                raise MissionError(f"{self.path}: {p.name} sends to its topside {topside!r}, which has no acomms")
            out.append({"src": p.params["modem_id"], "dest": modem_ids[topside] if topside else -1,
                        "rate": slot.get("rate", {}).get(p.params["type"], 0), "seconds": slot.get("seconds", 12)})
        return out
