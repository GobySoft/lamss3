# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Spermwhale navigating with HydroMAN 3 (needs the hydroman toolbox)."""

from pathlib import Path

from lamss.mission import variant

from missions.platform.auv.hybrid.lamss_hybrid import lamss_hybrid_hydroman
from missions.platform.auv.hybrid.lamss_hybrid.spermwhale import Spermwhale

MODEL = (Path(__file__).parent / "hydroman_model.txt").read_text()
# the actuators HydroMAN's model has, the value it reads of each, and the mode it has them in
ACTUATORS = "8:rpm:1, 9:rpm:1, 15:angle:1, 16:angle:1, 2:angle, 3:angle, 10:mass:2, 11:mass:2, 12:mass:2, 14:mass:2"


@variant("spermwhale_hydroman")
class SpermwhaleHydroMAN(Spermwhale):
    components = Spermwhale.components + lamss_hybrid_hydroman.COMPONENTS
    subsystems = lamss_hybrid_hydroman.SUBSYSTEMS
    overrides = lamss_hybrid_hydroman.overrides(MODEL, ACTUATORS)
