# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura navigating with HydroMAN 3, which runs in its own `nav` subsystem. Needs the hydroman
toolbox, named here only by its components' names."""

from pathlib import Path

from lamss.mission import Subsystem, variant

from missions.component.dvl_sim import DvlSim
from missions.component.health import Health
from missions.component.interprocess import Interprocess
from missions.component.logging import Logging
from missions.platform.auv.propellor.bluefin21 import FRONTSEAT_SIM, SENSOR_SIM
from missions.platform.auv.propellor.bluefin21.macrura import Macrura
from missions.platform.auv.propellor import Propellor

MODEL = (Path(__file__).parent / "macrura_hydroman_model.txt").read_text()


@variant("hydroman")
class MacruraHydroMAN(Macrura):
    components = Macrura.components + ["hydroman_client"]
    subsystems = Propellor.subsystems + [
        Subsystem("frontseat_sim", FRONTSEAT_SIM + [DvlSim], mode="sim"), SENSOR_SIM,
        Subsystem("nav", [Interprocess, Health, Logging, "hydroman"])]
    # the mission manager publishes HydroMAN's solution as NAV_*, instead of the frontseat
    overrides = {"subsystem.main.component.frontseat.publish_nav": False,
                 "subsystem.main.component.mission_manager.navigating_with_hydroman": True,
                 "subsystem.nav.component.hydroman.model": MODEL}
