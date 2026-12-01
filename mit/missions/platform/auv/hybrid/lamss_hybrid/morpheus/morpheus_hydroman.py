# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Morpheus navigating with HydroMAN 3 (needs the hydroman toolbox)."""

from pathlib import Path

from lamss.mission import variant

from missions.platform.auv.hybrid.lamss_hybrid import lamss_hybrid_hydroman
from missions.platform.auv.hybrid.lamss_hybrid.morpheus import Morpheus

MODEL = (Path(__file__).parent / "hydroman_model.txt").read_text()
# the actuators HydroMAN's model has, the value it reads of each, and the mode it has them in
ACTUATORS = "1:rpm"


@variant("morpheus_hydroman")
class MorpheusHydroMAN(Morpheus):
    components = Morpheus.components + lamss_hybrid_hydroman.COMPONENTS
    subsystems = lamss_hybrid_hydroman.SUBSYSTEMS
    overrides = lamss_hybrid_hydroman.overrides(MODEL, ACTUATORS)
