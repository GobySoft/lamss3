# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Goby3's iFrontSeat_bluefin, speaking the Bluefin Huxley protocol to the vehicle computer, or in
simulation to iBackSeatServer in the platform's frontseat_sim subsystem. At run time it connects to
`huxley_address`, the vehicle computer's address, which is site-specific and has no default."""

from lamss.mission import MissionError

from missions.component.frontseat import Frontseat


class BluefinFrontseat(Frontseat):
    params = {"huxley_address": None, "huxley_port": None, "publish_nav": True,
              "accepting_commands_hook": None}
    plugs = ["iFrontSeat_bluefin.moos.j2"]
    RUN_HUXLEY_PORT = 29500

    def derived(self):
        if self.mode == "run":
            return {"huxley_address": self.params["huxley_address"],
                    "huxley_port": self.params["huxley_port"] or self.RUN_HUXLEY_PORT,
                    "accepting_commands_hook": self.params["accepting_commands_hook"] or "BFCTL_TRIGGER"}
        port = self.params["huxley_port"]
        if port is None:
            sim = next((s for s in self.platform.resolved_subsystems if s.name == "frontseat_sim"), None)
            if sim is None or "backseat" not in sim.allocated_ports:
                raise MissionError(f"{self.path}: set huxley_port (no frontseat_sim serves one)")
            port = sim.allocated_ports["backseat"]
        return {"huxley_address": self.params["huxley_address"] or "localhost", "huxley_port": port,
                "accepting_commands_hook": self.params["accepting_commands_hook"] or "BFMSC_TRIGGER"}
