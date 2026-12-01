# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""goby_liaison and, while the MOOS apps run on a topside, pMarineViewer when it is installed and
there is a display to show it on (or `marine_viewer: true`). Liaison's Commander offers the cruise's
commands only in a subsystem with acomms."""

import os
import shutil

from lamss.mission import Component, MissionError

from missions.component.interprocess import Interprocess


class Viewer(Component):
    requires = [Interprocess]
    params = {"http_address": "localhost", "marine_viewer": "auto", "map_zoom": 12,
              "map_show_age": True, "map_show_depth": True}
    ports = {"liaison": "http"}
    plugs = ["goby_liaison.pb.cfg.j2", "pMarineViewer.moos.j2"]

    def marine_viewer(self):
        setting = self.params["marine_viewer"]
        if setting not in ("auto", True, False):
            raise MissionError(f"{self.path}: marine_viewer must be auto, true or false")
        moos = next(c for c in self.subsystem.components if c.name == "interprocess").params["moos"]
        if setting == "auto":
            display = os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY")
            # one window for the mission: vehicles carry a viewer in simulation too
            topside = self.platform.params.get("type") == "topside"
            return topside and moos and bool(display) and shutil.which("pMarineViewer") is not None
        return setting and moos

    def derived(self):
        # the Commander's messages go out through the subsystem's acomms
        return {"commander": any(c.name == "acomms" for c in self.subsystem.components)}

    def links(self):
        host = self.params["http_address"]
        host = "localhost" if host in ("0.0.0.0", "::") else host
        return {"map": f"http://{host}:{self.subsystem.allocated_ports['liaison']}/map"}

    def active_plugs(self):
        return self.plugs if self.marine_viewer() else ["goby_liaison.pb.cfg.j2"]
