# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""pICEXNav: the vehicle's side of the ICEX tracking range. From each TrackingResult for this vehicle
(ICEX20_TRACKING_VEHICLE_POS_IN, from the topside's tracker over acomms) it posts the camp's position
and drift (OPERATION_REFERENCE, which pLamssMissionManager's `follow_reference` follows) and, with
`hydroman`, the corrected position for HydroMAN (HYDROMAN_ICEX_TRACK_UPDATE, which iHydroMAN_LAMSS
passes on) and the ice camp's drift (ICECAMP_DRIFT, for pHM_DVLProcessor in the `nav` subsystem)."""

from lamss.mission import Component

from missions.component.interprocess import Interprocess


class IcexNav(Component):
    requires = [Interprocess]
    params = {"hydroman": False, "nav_buffer_seconds": 600}
    plugs = ["pICEXNav.moos.j2"]
