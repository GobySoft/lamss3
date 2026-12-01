# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The DURIP towed array on the vehicle: iDurip records the array through the DM7820 board into
two-second files, announced by SONAR_FILENAME for pLamssCBF as PassiveSonarSim's are in
simulation, and publishes the array's heading and position from its compasses. Only at run time,
on a vehicle with the board and lib_durip built (`LAMSS_SONAR_DURIP`). The array's own position
goes to `<ael_prefix>_NAV`, which leaves pLamssAEL's AEL_NAV in charge unless `ael_prefix` is
`AEL` and pLamssAEL is dropped."""

from lamss.mission import Component

from missions.component.interprocess import Interprocess


class Durip(Component):
    requires = [Interprocess]
    run_only = True
    # data_directory: null records into the subsystem's run directory
    params = {"data_directory": None, "file_seconds": 2, "gain": "GAIN_0DB",
              "inline_array_offset": -38.8, "nas_averaging_window": 1, "ael_prefix": "DURIP_AEL",
              "calibration": {"hdg_fore_offset": 0, "hdg_aft_offset": 0, "pitch_fore_offset": 0,
                              "pitch_aft_offset": 0}}
    plugs = ["iDurip.moos.j2"]
