# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""pICEXNav: the vehicle's side of the ICEX tracking range. From each TrackingResult for this vehicle
(ICEX20_TRACKING_VEHICLE_POS_IN, from the topside's tracker over acomms) it posts the camp's position
and drift (OPERATION_REFERENCE, which pLamssMissionManager's `follow_reference` follows) and, with
`hydroman`, the corrected position for HydroMAN (HYDROMAN_ICEX_TRACK_UPDATE, which iHydroMAN_LAMSS
passes on) and the ice camp's drift (ICECAMP_DRIFT, for pHM_DVLProcessor in the `nav` subsystem).

With `transmit_swap`, a VehicleTransmitSelection from the topside (ICEX_VEHICLE_TRANSMIT_SELECTION_IN)
moves the vehicle's transmissions between its 10 kHz modem and its 25 kHz listen modem: pAcommsHandler
swaps the two (the `netsim` acomms' `swap_on_reset`) and takes the acomms MAC cycle or the cruise's
`icex.slots_25khz`."""

from lamss.mission import Component, MissionError

from missions.component.interprocess import Interprocess


class IcexNav(Component):
    requires = [Interprocess]
    params = {"hydroman": False, "nav_buffer_seconds": 600, "transmit_swap": False}
    plugs = ["pICEXNav.moos.j2"]

    def derived(self):
        if not self.params["transmit_swap"]:
            return {}
        cruise = self.platform.parent.parent
        slots_25khz = cruise.params.get("icex", {}).get("slots_25khz")
        if not slots_25khz:
            raise MissionError(f"{self.path}: transmit_swap needs cruise {cruise.name}'s icex.slots_25khz")
        acomms = [c for c in self.subsystem.components if c.name == "acomms"]
        if not acomms or not acomms[0].params.get("swap_on_reset"):
            raise MissionError(f"{self.path}: transmit_swap needs acomms with swap_on_reset in {self.subsystem.name}")
        return {"cycles": {"cycle_10khz": acomms[0].slots(), "cycle_25khz": slots_25khz}}
