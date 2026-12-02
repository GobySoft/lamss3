# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Massachusetts Bay AUV Testbed (MBAT), centred on the dumping area east of Boston."""

from lamss.mission import Cruise

from missions.environment.atlantic.mass_bay import MassBay
from missions.fleet.mit_bf21 import MitBf21


class Mbat(Cruise):
    fleet = MitBf21
    environment = MassBay
    params = {"datum": {"lat": 42.40587, "lon": -70.5619},
              "op_box": [[-4000, -4000], [-4000, 4000], [4000, 4000], [4000, -4000]],
              "gateway_buoy": {"x": 0, "y": -800},
              # none at launch: send one (LAMSS_SIMULATE_TARGET), or use the auto_target variant
              "target": None,
              # goby_liaison's commander queues these for pAcommsHandler through the gateway
              "commands": [{"type": "lamss.autonomy.LAMSS_DEPLOY", "group": "lamss::goby::pAcommsHandler_multiplex"},
                           {"type": "lamss.virtual_ocean.LAMSS_SIMULATE_TARGET",
                            "group": "lamss::goby::pAcommsHandler_multiplex"}],
              "acomms": {"messages": ["lamss_status", "lamss_deploy", "lamss_track", "lamss_simulate_target",
                                      "lamss_contact", "view_point", "view_polygon", "view_seglist"],
                         "slot": {"seconds": 12, "rate": {"topside": 0, "auv": 1}}}}
