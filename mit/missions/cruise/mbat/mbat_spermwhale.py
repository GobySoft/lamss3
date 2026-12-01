# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The mbat cruise with Spermwhale (modem 5) in Macrura's place and acomms slot."""

from lamss.mission import variant

from missions.cruise.mbat import Mbat


@variant("spermwhale")
class MbatSpermwhale(Mbat):
    overrides = {"cruise.acomms.slots": [{**slot, "src": 5} if slot["src"] == 4 else slot
                                         for slot in Mbat.params["acomms"]["slots"]]}
