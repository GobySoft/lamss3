# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The smallest runnable mission: one topside with the core components, used by CI."""

from lamss.mission import Cruise

from missions.environment.synthetic import Synthetic
from missions.fleet.example_fleet import ExampleFleet


class Example(Cruise):
    fleet = ExampleFleet
    environment = Synthetic
    params = {"datum": {"lat": 42.358, "lon": -71.087}}
