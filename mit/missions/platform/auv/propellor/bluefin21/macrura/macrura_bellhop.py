# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Macrura with BELLHOP ray acoustics in its simulated passive sonar: uSimPassiveSonar asks iBellhop
for arrivals from each target, instead of using analytic rays alone."""

from lamss.mission import Subsystem, variant

from missions.component.bellhop import Bellhop
from missions.component.passive_sonar_sim import PassiveSonarSim
from missions.platform.auv.propellor import Propellor
from missions.platform.auv.propellor.bluefin21 import FRONTSEAT_SIM, SENSOR_SIM_COMPONENTS
from missions.platform.auv.propellor.bluefin21.macrura import Macrura


@variant("bellhop")
class MacruraBellhop(Macrura):
    subsystems = Propellor.subsystems + [
        Subsystem("frontseat_sim", FRONTSEAT_SIM, mode="sim"),
        Subsystem("sensor_sim", [PassiveSonarSim(bellhop=True) if c is PassiveSonarSim else c
                                 for c in SENSOR_SIM_COMPONENTS] + [Bellhop], mode="sim")]
