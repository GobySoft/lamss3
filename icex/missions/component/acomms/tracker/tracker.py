# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The topside's acomms through lamss_icex_tracker (`icex_tracker`, in the same subsystem):
pAcommsHandler's UDP driver sends every frame to the tracker, which transmits it on the selected
buoy's modem and returns what the buoys receive."""

from lamss.mission import MissionError

from missions.component.acomms import Acomms


class TrackerAcomms(Acomms):
    ports = ["acomms"]

    def derived(self):
        out = super().derived()
        if not any(c.name == "icex_tracker" for c in self.subsystem.components):
            raise MissionError(f"{self.path}: needs icex_tracker in {self.subsystem.name}")
        return out
