# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The fleet with Spermwhale in place of Macrura, navigating with HydroMAN 3."""

from lamss.mission import variant

from missions.fleet.mit_bf21.mit_bf21_spermwhale import MitBf21Spermwhale


@variant("spermwhale_hydroman")
class MitBf21SpermwhaleHydroMAN(MitBf21Spermwhale):
    pass
