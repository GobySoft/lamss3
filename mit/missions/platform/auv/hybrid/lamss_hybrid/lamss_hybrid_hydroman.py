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


def overrides(model: str, actuators: str) -> dict:
    """A hybrid's overrides that hand its navigation to HydroMAN."""
    return {"subsystem.main.component.mission_manager.navigating_with_hydroman": True,
            "subsystem.main.component.hydroman_client.hybrid_actuators": actuators,
            "subsystem.nav.component.hydroman.model": model}
