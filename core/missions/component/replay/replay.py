# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""goby_playback, publishing a goby_logger file recorded by this subsystem into it again, its times
shifted so that the recording starts now. Without a `log` nothing is played. `group_map` maps a
recorded group (a regex) to the group it is published on ($& the recorded group, $1 the first
capture), e.g. to keep a recorded output apart from that of an app run again on the recording.
While it plays, the subsystem's gateway also loads `gateway_plugin`, which posts the recorded MOOS
variables a converted log carries into the MOOSDB; `auto` loads it when it is installed.
`time_fields` are the fields that hold a time since 1970 without saying so in their .proto, shifted
with the rest."""

import functools
import os
import shutil
import subprocess
from pathlib import Path

from lamss.mission import Component, MissionError, Process
from missions.component.interprocess import Interprocess

GATEWAY_PLUGIN = "liblamss_replay_moos_gateway_plugin.so"
TIME_FIELDS = [{"type": "lamss.core.LegacyNodeReport", "field": "utc_time", "udunits": "s"},
               {"type": "lamss.core.LegacyNodeReport", "field": "time", "udunits": "s"},
               {"type": "lamss.core.LAMSS_STATUS", "field": "timestamp", "udunits": "s"}]


class Replay(Component):
    in_replay = True
    requires = [Interprocess]
    # a ::out group is the gateway's input to the MOOSDB, whose translations back are in the
    # recording too; the live gateway would translate it a second time
    params = {"log": None, "rate": 1.0, "start_from_offset": 0, "start_delay": 1, "shift_time": "auto",
              "group_regex": "(?!.*::out$).*", "group_map": {}, "gateway_plugin": "auto",
              "time_fields": TIME_FIELDS}
    plugs = ["goby_playback.pb.cfg.j2"]
    # ends with the recording; its first positional argument would be the log, not the configuration
    processes = [Process("goby_playback", "goby_playback -c goby_playback.pb.cfg", autorestart=False,
                         startsecs=0)]

    def active_plugs(self):
        return self.plugs if self.params["log"] else []

    def gateway_plugins(self, paths):
        """The gateway plugins the subsystem's interprocess component loads for this replay."""
        setting = self.params["gateway_plugin"]
        if setting not in ("auto", True, False):
            raise MissionError(f"{self.path}: gateway_plugin must be auto, true or false")
        if not self.params["log"] or not setting:
            return []
        if setting == "auto" and not (Path(paths["prefix"]) / "lib" / GATEWAY_PLUGIN).is_file():
            return []
        return [GATEWAY_PLUGIN]

    def derived(self):
        if not self.params["log"]:
            return {}
        log = Path(self.params["log"]).expanduser().resolve()
        if not log.is_file():
            raise MissionError(f"{self.path}: log {self.params['log']} is not a file")
        if self.params["rate"] <= 0:
            raise MissionError(f"{self.path}: rate must be positive")
        if not isinstance(self.params["group_map"], dict):
            raise MissionError(f"{self.path}: group_map must map a group regex to the group to publish on")
        extended = playback_shifts_time(shutil.which("goby_playback"))
        shift = self.params["shift_time"]
        if shift not in ("auto", True, False):
            raise MissionError(f"{self.path}: shift_time must be auto, true or false")
        if (shift is True or self.params["group_map"]) and not extended:
            raise MissionError(f"{self.path}: shift_time and group_map need a goby_playback with "
                               f"them (goby3 3.0 branch from GobySoft/goby3#543)")
        return {"log": str(log), "shift": extended if shift == "auto" else shift}


@functools.lru_cache(maxsize=None)
def _playback_shifts_time(path, mtime):
    try:
        result = subprocess.run([path, "--example_config"], capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.SubprocessError):
        return False
    return "shift_time" in result.stdout


def playback_shifts_time(path):
    if path is None:
        return False
    return _playback_shifts_time(path, os.stat(path).st_mtime)
