# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""goby_logger, writing every interprocess message to the subsystem's log directory."""

from lamss.mission import Component

from missions.component.interprocess import Interprocess


class Logging(Component):
    requires = [Interprocess]
    params = {"group_regex": ".*", "type_regex": ".*"}
    plugs = ["goby_logger.pb.cfg.j2"]
