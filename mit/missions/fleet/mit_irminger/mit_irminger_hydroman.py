# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The Irminger fleet with Macrura navigating with HydroMAN 3, as in mbat's hydroman variant."""

from lamss.mission import variant

from missions.fleet.mit_irminger import MitIrminger
from missions.platform.auv.propellor.bluefin21.macrura.macrura_hydroman import FLEET_OVERRIDES


@variant("hydroman")
class MitIrmingerHydroMAN(MitIrminger):
    overrides = FLEET_OVERRIDES
