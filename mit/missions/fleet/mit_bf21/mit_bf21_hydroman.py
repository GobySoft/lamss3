# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The fleet with Macrura navigating with HydroMAN 3: its mission manager publishes HydroMAN's
solution as NAV_*, instead of the frontseat."""

from lamss.mission import variant

from missions.fleet.mit_bf21 import MitBf21
from missions.platform.auv.propellor.bluefin21.macrura.macrura_hydroman import MODEL


@variant("hydroman")
class MitBf21HydroMAN(MitBf21):
    overrides = {
        "platform.macrura.subsystem.main.component.frontseat.publish_nav": False,
        "platform.macrura.subsystem.main.component.mission_manager.navigating_with_hydroman": True,
        "platform.macrura.subsystem.nav.component.hydroman.model": MODEL}
