# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The LAMSS hybrid UUVs, which propel or glide, with a LAMSS backseat, acomms to the topside and
the DURIP towed array. In simulation frontseat_sim simulates the vehicle and its autopilot, linked
to main by pMOOSLink, and sensor_sim the array and the targets it hears. Each vehicle's `hybrid`
param holds its hull, actuators and control gains (files beside it)."""

from pathlib import Path

from lamss.mission import Subsystem, by_mode, optional

from missions.component.acomms.micromodem import MicromodemAcomms
from missions.component.acomms.udp import UdpAcomms
from missions.component.auv_behaviors import AuvBehaviors
from missions.component.frontseat.lamss_frontseat import HybridFrontseat
from missions.component.frontseat_sim.hybrid_sim import HybridFrontseatSim
from missions.component.gps_sim import GpsSim
from missions.component.health import Health
from missions.component.interprocess import Interprocess
from missions.component.logging import Logging
from missions.component.moos_link import MoosLink
from missions.component.passive_sonar_sim import PassiveSonarSim
from missions.component.sonar.passive import PassiveSonar
from missions.component.targets import Targets
from missions.platform.auv.hybrid import Hybrid

FRONTSEAT_SIM_LINK = MoosLink(
    inputs=["DESIRED_HEADING", "DESIRED_SPEED", "DESIRED_DEPTH", "DESIRED_GLIDESLOPE", "DESIRED_BUOYANCY",
            "GLIDER_MODE", "LAT_ORIGIN", "LONG_ORIGIN"],
    outputs=["FRONTSEAT_LATITUDE", "FRONTSEAT_LONGITUDE", "FRONTSEAT_DEPTH", "FRONTSEAT_YAW", "FRONTSEAT_PITCH",
             "FRONTSEAT_ROLL", "FRONTSEAT_SPEED", "FRONTSEAT_ALTITUDE", "FRONTSEAT_RPM",
             "GPS_SIM_UPDATE_RECEIVED:FRONTSEAT_GPS_UPDATE_RECEIVED", "ACTUATOR_DATA",
             "HYDROMAN_SIM_DVL_U:FRONTSEAT_DVL_U", "HYDROMAN_SIM_DVL_V:FRONTSEAT_DVL_V",
             "HYDROMAN_SIM_DVL_W:FRONTSEAT_DVL_W"])
SENSOR_SIM_LINK = MoosLink(
    inputs=["NAV_X", "NAV_Y", "NAV_Z", "NAV_DEPTH", "NAV_HEADING", "NAV_YAW", "NAV_SPEED", "NAV_PITCH",
            "NAV_ROLL", "NAV_LAT", "NAV_LONG", "LAT_ORIGIN", "LONG_ORIGIN", "VEHICLE_NAME",
            "SONAR_CONTROL", "TGT_STATE_IN", "NODE_REPORT"],
    outputs=["SONAR_DIR", "SONAR_FILE_NUM", "SONAR_FILENAME"])
FRONTSEAT_SIM = [Interprocess, Health, Logging, HybridFrontseatSim, GpsSim, FRONTSEAT_SIM_LINK]
SENSOR_SIM = Subsystem("sensor_sim", [Interprocess, Health, Logging, Targets, PassiveSonarSim, SENSOR_SIM_LINK,
                                     optional("viewer")], mode="sim")


def vehicle(directory: Path) -> dict:
    return {key: (directory / f"{app}.txt").read_text()
            for key, app in (("sim", "uSimUnderseaVehicle_Vlamss"), ("actuator_map", "pActuatorMap_HybridUUV"),
                             ("control", "pControlEngine_Vlamss"))}


class LamssHybrid(Hybrid):
    params = {"hybrid": None}
    components = Hybrid.components + [HybridFrontseat, by_mode(sim=UdpAcomms, run=MicromodemAcomms),
                                       AuvBehaviors(glider=True), PassiveSonar]
    subsystems = Hybrid.subsystems + [Subsystem("frontseat_sim", FRONTSEAT_SIM, mode="sim"), SENSOR_SIM]
