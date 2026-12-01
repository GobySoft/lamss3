# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Massachusetts Bay AUV Testbed (MBAT), centred on the dumping area east of Boston."""

from lamss.mission import Cruise

from missions.environment.atlantic.mass_bay import MassBay
from missions.fleet.mit_bf21 import MitBf21


class Mbat(Cruise):
    fleet = MitBf21
    environment = MassBay
    params = {"datum": {"lat": 42.40587, "lon": -70.5619}}
