# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""iLamssFrontSeat: a hybrid UUV's FRONTSEAT_* state, which reaches main over pMOOSLink, as the
goby frontseat interface's IFS_DATA_IN for pLamssMissionManager."""

from missions.component.frontseat import Frontseat


class HybridFrontseat(Frontseat):
    plugs = ["iLamssFrontSeat.moos.j2"]
