# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The LAMSS Display Center. On a topside, lamssDC_server serves the page and relays plots from
btr_plot and tloss_display; on a vehicle, small_uVis, btr_plot (of the beamformer's BEAM_DATA) and,
when the environment's ocean_model is an EEOF set, eeof_plot send their plots to the server of the
vehicle's topside. The programs read MOOS through pymoos and run in the Display Center's Python
environment (lamss_display_venv)."""

from lamss.mission import Component, MissionError

from missions.component.interprocess import Interprocess


class Displays(Component):
    in_replay = True
    requires = [Interprocess]
    params = {"http_address": "localhost", "server": "auto", "tloss_directory": None,
              "tloss": {"min_r": 0, "max_r": 1000, "delta_r": 10, "min_depth": 0, "max_depth": 300,
                        "delta_z": 5, "svp_interval": 30, "shd_interval": 30}}
    ports = {"display_center": "http", "display_center_ws": "http"}
    plugs = ["lamssDC_server.moos.j2", "btr_plot.moos.j2", "tloss_display.moos.j2", "small_uVis.moos.j2",
             "eeof_plot.moos.j2"]

    def is_server(self):
        setting = self.params["server"]
        if setting not in ("auto", True, False):
            raise MissionError(f"{self.path}: server must be auto, true or false")
        if setting == "auto":
            return self.platform.params.get("type") == "topside"
        return setting

    def active_ports(self):
        return self.ports if self.is_server() else []

    def active_plugs(self):
        if self.is_server():
            return ["lamssDC_server.moos.j2", "btr_plot.moos.j2", "tloss_display.moos.j2"]
        plugs = ["small_uVis.moos.j2", "btr_plot.moos.j2"]
        return plugs + ["eeof_plot.moos.j2"] if self.eof_file() else plugs

    def eof_file(self):
        """The environment's EEOF set (a lamss-virtual-ocean bucket key), if it has one."""
        environment = self.platform.parent.parent.resolved_environment
        model = environment.params.get("ocean_model") if environment else None
        return model.get("eof_file") if model and model.get("kind") == "EEOF" else None

    def server(self):
        """The displays component whose lamssDC_server this one's plot servers send to."""
        if self.is_server():
            return self
        topside = self.platform.params.get("topside")
        platform = next((p for p in self.platform.parent.resolved_platforms if p.name == topside), None)
        if platform is None:
            raise MissionError(f"{self.path}: platform {self.platform.name} names no topside for its displays")
        main = next(s for s in platform.resolved_subsystems if s.name == platform.main_subsystem)
        server = next((c for c in main.components if isinstance(c, Displays) and c.is_server()), None)
        if server is None:
            raise MissionError(f"{self.path}: topside {topside} runs no displays server for "
                               f"{self.platform.name}'s plots")
        return server

    def address(self):
        """Where other programs reach the server."""
        server = self.server()
        host = server.params["http_address"]
        if host in ("0.0.0.0", "::"):
            host = server.subsystem.params["host"]
        return host

    def derived(self):
        server = self.server()
        ports = server.subsystem.allocated_ports
        out = {"server_host": self.address(), "server_ws_port": ports["display_center_ws"],
               "server_http_port": ports["display_center"]}
        if self.is_server():
            # tloss_display's default pair: this topside and the first vehicle it commands
            vehicles = [p.name for p in self.platform.parent.resolved_platforms
                        if p.params.get("topside") == self.platform.name]
            out["tloss_vehicles"] = [self.platform.name, vehicles[0] if vehicles else "unknown"]
        return out

    def links(self):
        if not self.is_server():
            return {}
        host = self.address()
        host = "localhost" if host in ("0.0.0.0", "::") else host
        return {"displays": f"http://{host}:{self.subsystem.allocated_ports['display_center']}/"}
