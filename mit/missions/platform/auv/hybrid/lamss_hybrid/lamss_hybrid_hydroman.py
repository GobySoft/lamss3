# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""A LAMSS hybrid navigating with HydroMAN 3 in its own `nav` subsystem, uSimDVL giving it bottom
track. Needs the hydroman toolbox, named here only by its components' names."""

from lamss.mission import Subsystem

from missions.component.dvl_sim import DvlSim
from missions.component.health import Health
from missions.component.interprocess import Interprocess
from missions.component.logging import Logging
from missions.platform.auv.hybrid import Hybrid
from missions.platform.auv.hybrid.lamss_hybrid import FRONTSEAT_SIM, SENSOR_SIM

COMPONENTS = ["hydroman_client"]
SUBSYSTEMS = Hybrid.subsystems + [
    Subsystem("frontseat_sim", FRONTSEAT_SIM + [DvlSim], mode="sim"), SENSOR_SIM,
    Subsystem("nav", [Interprocess, Health, Logging, "hydroman"])]


def overrides(platform: str, model: str, actuators: str) -> dict:
    """A fleet's overrides that hand the platform's navigation to HydroMAN."""
    return {f"platform.{platform}.subsystem.main.component.mission_manager.navigating_with_hydroman": True,
            f"platform.{platform}.subsystem.main.component.hydroman_client.hybrid_actuators": actuators,
            f"platform.{platform}.subsystem.nav.component.hydroman.model": model}
