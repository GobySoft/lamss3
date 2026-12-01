# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The ship with the LAMSS Display Center's server, BTR and TLoss plots (gui toolbox)."""

from lamss.mission import variant

from missions.platform.topside.mit_topside import MitTopside


@variant("displays")
class MitTopsideDisplays(MitTopside):
    # by name, so that mit does not need gui unless this variant is used
    components = MitTopside.components + ["displays"]
