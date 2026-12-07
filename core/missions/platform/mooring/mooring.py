# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
from lamss.mission import Platform

from missions.component.health import Health
from missions.component.interprocess import Interprocess
from missions.component.logging import Logging
from missions.component.replay import Replay


class Mooring(Platform):
    params = {"type": "mooring"}
    components = [Interprocess, Health, Logging]
    replay_components = [Replay]
