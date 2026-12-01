# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Resolution with the LAMSS Display Center's server, BTR and TLoss plots (gui toolbox)."""

from lamss.mission import variant

from missions.platform.topside.resolution import Resolution


@variant("displays")
class ResolutionDisplays(Resolution):
    # by name, so that mit does not need gui unless this variant is used
    components = Resolution.components + ["displays"]
