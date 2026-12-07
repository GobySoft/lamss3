# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""goby_logger, writing every interprocess message to the subsystem's log directory, and, while the
subsystem runs a MOOSDB, pLogger writing its MOOS variables there as an alog."""

from lamss.mission import Component

from missions.component.interprocess import Interprocess


class Logging(Component):
    in_replay = True
    requires = [Interprocess]
    params = {"group_regex": ".*", "type_regex": ".*", "moos_wildcard": True}
    plugs = ["goby_logger.pb.cfg.j2", "pLogger.moos.j2"]

    def active_plugs(self):
        interprocess = next(c for c in self.subsystem.components if isinstance(c, Interprocess))
        return self.plugs if interprocess.params["moos"] else ["goby_logger.pb.cfg.j2"]
