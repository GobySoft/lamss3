# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""One gobyd per subsystem and, until the MOOS apps are rewritten, a MOOSDB bridged to it by
lamss_goby_moos_gateway with the lamss plugin, any in `gateway_plugins` (library file names,
for a toolbox's own translations) and those another component of the subsystem asks for with a
`gateway_plugins(paths)` method, as replay does. MOOS app components add their ProcessConfig to the
subsystem's MOOS file as `.moos.j2` plugs."""

from pathlib import Path

from lamss.mission import Component, MissionError, Process
from lamss.mission.render import socket_path


class Interprocess(Component):
    in_replay = True
    params = {"moos": True, "verbosity": "WARN", "gateway_plugins": []}
    ports = ["moosdb"]

    def active_ports(self):
        return self.ports if self.params["moos"] else []

    # MOOSDB.moos.j2 is the MOOS file's header
    plugs = ["gobyd.pb.cfg.j2", "MOOSDB.moos.j2", "goby_moos_gateway.pb.cfg.j2"]
    processes = [Process("goby_moos_gateway", "lamss_goby_moos_gateway goby_moos_gateway.pb.cfg",
                         health=True)]

    def active_plugs(self):
        return self.plugs if self.params["moos"] else ["gobyd.pb.cfg.j2"]

    def derived(self):
        if self.params["verbosity"] not in ("QUIET", "WARN", "VERBOSE", "DEBUG1", "DEBUG2", "DEBUG3"):
            raise MissionError(f"{self.path}: verbosity must be a goby glog verbosity, "
                               f"not {self.params['verbosity']!r}")
        main = self.subsystem.name == self.platform.main_subsystem
        return {"community": self.platform.name if main else f"{self.platform.name}_{self.subsystem.name}"}

    def settings(self, paths):
        return {"platform": self.platform.name,
                "socket_name": str(socket_path(Path(paths["run"]), "gobyd"))}

    def environment(self, paths):
        s = self.settings(paths)
        env = {"GOBY_INTERPROCESS": f'platform: "{s["platform"]}" socket_name: "{s["socket_name"]}"'}
        plugins = list(self.params["gateway_plugins"])
        for c in self.subsystem.components:
            if c is not self and hasattr(c, "gateway_plugins"):
                plugins += [p for p in c.gateway_plugins(paths) if p not in plugins]
        if self.params["moos"] and plugins:
            env["LAMSS_GATEWAY_PLUGINS"] = ":".join(plugins)
        return env

    def test_endpoint(self, paths):
        return {"zeromq": self.settings(paths)}
