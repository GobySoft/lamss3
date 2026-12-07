# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""goby_liaison and, while the MOOS apps run on a topside, pMarineViewer when it is installed and
there is a display to show it on (or `marine_viewer: true`). Liaison's Commander offers the cruise's
commands only in a subsystem with acomms, and none in a replay. With `map_overlays` the Map tab also
draws the cruise's op box, gateway buoy and an x/y grid, the features the gateway publishes and, in
a replay, the labels of the cruise's recording; `auto` turns them on when the installed goby_liaison
supports them. `liaison_plugins` (library file names) adds a toolbox's Liaison tabs."""

import functools
import math
import os
import shutil
import subprocess

from lamss.mission import Component, MissionError

from missions.component.interprocess import Interprocess


class Viewer(Component):
    in_replay = True
    requires = [Interprocess]
    params = {"http_address": "localhost", "marine_viewer": "auto", "map_zoom": 12,
              "map_show_age": True, "map_show_depth": True,
              "map_overlays": "auto", "map_grid_spacing": 500, "map_grid_extent": 2000,
              "liaison_plugins": []}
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

    def map_overlays(self):
        setting = self.params["map_overlays"]
        if setting not in ("auto", True, False):
            raise MissionError(f"{self.path}: map_overlays must be auto, true or false")
        if setting == "auto":
            return liaison_has_map_features(shutil.which("goby_liaison"))
        return setting

    def map_grid(self):
        """Lines at least `map_grid_spacing` apart, widened to a 1-2-5 step so that there are at most
        `MAX_GRID_LINES` either side of the datum, out to the op box or `map_grid_extent`."""
        op_box = self.platform.parent.parent.params.get("op_box")
        extent = (max(abs(c) for vertex in op_box for c in vertex) if op_box
                  else self.params["map_grid_extent"])
        spacing = self.params["map_grid_spacing"]
        if spacing <= 0 or extent <= 0:
            raise MissionError(f"{self.path}: map_grid_spacing and the grid's extent must be positive")
        spacing = max(spacing, nice_step(extent / MAX_GRID_LINES))
        return {"spacing": spacing, "extent": math.ceil(extent / spacing) * spacing}

    def derived(self):
        overlays = self.map_overlays()
        # the Commander's messages go out through the subsystem's acomms; a replay sends nothing
        out = {"commander": self.mode != "replay"
               and any(c.name == "acomms" for c in self.subsystem.components),
               "overlays": overlays}
        if overlays:
            out["grid"] = self.map_grid()
            out["labels"] = self.recording_labels()
        return out

    def recording_labels(self):
        """In replay, the labels of the recorded nodes, beside the platforms they play into."""
        recording = self.platform.parent.parent.params.get("recording")
        if self.mode != "replay" or not recording:
            return []
        return [{"platform": n["platform"], "label": n["label"]} for n in recording["nodes"] if n["label"]]

    def links(self):
        host = self.params["http_address"]
        host = "localhost" if host in ("0.0.0.0", "::") else host
        return {"map": f"http://{host}:{self.subsystem.allocated_ports['liaison']}/map"}

    def active_plugs(self):
        return self.plugs if self.marine_viewer() else ["goby_liaison.pb.cfg.j2"]

    def environment(self, paths):
        plugins = self.params["liaison_plugins"]
        return {"GOBY_LIAISON_PLUGINS": ":".join(plugins)} if plugins else {}


MAX_GRID_LINES = 20


def nice_step(minimum):
    """The smallest 1, 2 or 5 times a power of ten that is at least `minimum`."""
    power = 10 ** math.floor(math.log10(minimum))
    return next(m * power for m in (1, 2, 5, 10) if m * power >= minimum)


@functools.lru_cache(maxsize=None)
def _liaison_has_map_features(path, mtime):
    try:
        result = subprocess.run([path, "--example_config"], capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.SubprocessError):
        return False
    return "feature_group_regex" in result.stdout


def liaison_has_map_features(path):
    """Whether this goby_liaison draws map features (goby3 3.0 branch from f0a744e0, 3.8.0)."""
    if path is None:
        return False
    try:
        mtime = os.stat(path).st_mtime_ns
    except OSError:
        return False
    return _liaison_has_map_features(os.path.realpath(path), mtime)
