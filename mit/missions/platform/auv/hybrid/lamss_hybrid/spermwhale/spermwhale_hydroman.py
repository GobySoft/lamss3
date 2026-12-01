# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Spermwhale navigating with HydroMAN 3 (needs the hydroman toolbox)."""

from pathlib import Path

from lamss.mission import variant

from missions.platform.auv.hybrid.lamss_hybrid import lamss_hybrid_hydroman
from missions.platform.auv.hybrid.lamss_hybrid.spermwhale import Spermwhale

MODEL = (Path(__file__).parent / "hydroman_model.txt").read_text()
# the actuators HydroMAN's model uses, and which of their values it reads
ACTUATORS = "8:rpm, 9:rpm, 2:angle, 3:angle, 15:angle, 16:angle, 10:mass, 11:mass, 12:mass, 14:mass"


@variant("spermwhale_hydroman")
class SpermwhaleHydroMAN(Spermwhale):
    components = Spermwhale.components + lamss_hybrid_hydroman.COMPONENTS
    subsystems = lamss_hybrid_hydroman.SUBSYSTEMS
