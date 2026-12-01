# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

from lamss.mission import Component, Process


class Daemon(Component):
    params = dict(seconds=300)
    ports = ["daemon"]
    plugs = ["daemon.cfg.j2"]
    processes = [Process("daemon", "sleep {{ component.daemon.seconds }}")]

    def environment(self, paths):
        return {"DAEMON_PORT": str(self.subsystem.allocated_ports["daemon"])}
