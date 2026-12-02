# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The Irminger Sea cruise: Macrura from R/V Pelagia in NRL's box 3, with the same platforms, acomms
and behaviours as MBAT."""

from lamss.mission import Cruise

from missions.environment.atlantic.irminger_sea import IrmingerSea
from missions.fleet.mit_irminger import MitIrminger


class Irminger(Cruise):
    fleet = MitIrminger
    environment = IrmingerSea
    params = {"datum": {"lat": 45.0, "lon": -35.0},
              "op_box": [[-100000, -100000], [-100000, 100000], [100000, 100000], [100000, -100000]],
              "gateway_buoy": {"x": -200, "y": -200},
              "target": None,
              "commands": [{"type": "lamss.autonomy.LAMSS_DEPLOY", "group": "lamss::goby::pAcommsHandler_multiplex"},
                           {"type": "lamss.virtual_ocean.LAMSS_SIMULATE_TARGET",
                            "group": "lamss::goby::pAcommsHandler_multiplex"}],
              "acomms": {"messages": ["lamss_status", "lamss_deploy", "lamss_track", "lamss_simulate_target",
                                      "lamss_contact", "view_point", "view_polygon", "view_seglist"],
                         "slot": {"seconds": 12, "rate": {"topside": 0, "auv": 1}}}}
