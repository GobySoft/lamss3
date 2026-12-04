# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura under the ice navigating with HydroMAN 3, as in ICEX20: its DVL looks up and tracks the
drifting ice, HydroMAN runs in ice-tracking mode with the camp's drift, and pICEXNav feeds it the
tracking range's fixes. Needs the hydroman toolbox, which icex requires."""

from lamss.mission import Subsystem, replace, variant

from missions.component.dvl_sim import DvlSim
from missions.component.health import Health
from missions.component.icex_nav import IcexNav
from missions.component.interprocess import Interprocess
from missions.component.logging import Logging
from missions.component.moos_link import MoosLink
from missions.platform.auv.macrura_ice import MacruraIce
from missions.platform.auv.propellor import Propellor
from missions.platform.auv.propellor.bluefin21 import FRONTSEAT_SIM
from missions.platform.auv.propellor.bluefin21.macrura.macrura_hydroman import MODEL


@variant("hydroman")
class MacruraIceHydroMAN(MacruraIce):
    components = replace(MacruraIce.components, IcexNav, IcexNav(hydroman=True)) + ["hydroman_client"]
    subsystems = Propellor.subsystems + [
        Subsystem("frontseat_sim", FRONTSEAT_SIM + [DvlSim(ice_tracking=True)], mode="sim"),
        Subsystem("nav", [Interprocess, Health, Logging, "hydroman", MoosLink(inputs=["ICECAMP_DRIFT"])])]
    overrides = {"subsystem.main.component.frontseat.publish_nav": False,
                 "subsystem.main.component.mission_manager.navigating_with_hydroman": True,
                 "subsystem.nav.component.hydroman.model": MODEL,
                 "subsystem.nav.component.hydroman.ice_tracking": True}
