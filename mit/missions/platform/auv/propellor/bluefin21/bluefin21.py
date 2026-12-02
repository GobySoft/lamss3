# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""MIT's Bluefin 21, with a LAMSS backseat, acomms to the topside and the DURIP towed array. In
simulation frontseat_sim stands in for the vehicle, and sensor_sim simulates the array and the
targets it hears, linked to main by pMOOSLink. At run time iDurip records the array."""

from lamss.mission import Subsystem, by_mode, optional

from missions.component.acomms.micromodem import MicromodemAcomms
from missions.component.acomms.udp import UdpAcomms
from missions.component.auv_behaviors import AuvBehaviors
from missions.component.durip import Durip
from missions.component.frontseat.bluefin import BluefinFrontseat
from missions.component.frontseat_sim.bluefin_sim import BluefinFrontseatSim
from missions.component.gps_sim import GpsSim
from missions.component.health import Health
from missions.component.interprocess import Interprocess
from missions.component.logging import Logging
from missions.component.moos_link import MoosLink
from missions.component.passive_sonar_sim import PassiveSonarSim
from missions.component.sonar.passive import PassiveSonar
from missions.component.targets import Targets
from missions.platform.auv.propellor import Propellor

SENSOR_SIM_LINK = MoosLink(
    inputs=["NAV_X", "NAV_Y", "NAV_Z", "NAV_DEPTH", "NAV_HEADING", "NAV_YAW", "NAV_SPEED", "NAV_PITCH",
            "NAV_ROLL", "NAV_LAT", "NAV_LONG", "LAT_ORIGIN", "LONG_ORIGIN", "VEHICLE_NAME",
            "SONAR_CONTROL", "TGT_STATE_IN", "NODE_REPORT"],
    outputs=["SONAR_DIR", "SONAR_FILE_NUM", "SONAR_FILENAME"])

FRONTSEAT_SIM = [Interprocess, Health, Logging, BluefinFrontseatSim, GpsSim]
SENSOR_SIM_COMPONENTS = [Interprocess, Health, Logging, Targets, PassiveSonarSim, SENSOR_SIM_LINK,
                         optional("viewer")]
SENSOR_SIM = Subsystem("sensor_sim", SENSOR_SIM_COMPONENTS, mode="sim")


class Bluefin21(Propellor):
    components = Propellor.components + [BluefinFrontseat, by_mode(sim=UdpAcomms, run=MicromodemAcomms),
                                          AuvBehaviors, PassiveSonar]
    run_components = Propellor.run_components + [Durip]
    subsystems = Propellor.subsystems + [Subsystem("frontseat_sim", FRONTSEAT_SIM, mode="sim"), SENSOR_SIM]
