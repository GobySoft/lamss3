# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""ICEX20: Macrura under the ice of the Beaufort Sea, March 2020, navigating by HydroMAN corrected by
the ice camp's tracking range: four buoys about 1.5 km from the camp, each with a modem transmitting
at 30 m or 90 m and receivers at 30 m and 90 m, and a modem in the hydrohole. The datum is the one
the camp used on 2020-03-10; slots are 15 s, alternating the camp and the vehicle, which sends to
the camp through the buoys at 10 kHz or, transmitting on its 25 kHz modem, to the hydrohole's."""

from lamss.mission import Cruise

from missions.environment.arctic.beaufort_sea import BeaufortSea
from missions.fleet.icex_camp import IcexCamp


class Icex20(Cruise):
    fleet = IcexCamp
    environment = BeaufortSea
    params = {"datum": {"lat": 71.17911, "lon": -142.40474},
              "op_box": [[-5000, -5000], [-5000, 5000], [5000, 5000], [5000, -5000]],
              # the obstacle the vehicle keeps clear of: the hydrohole, at the camp
              "gateway_buoy": {"x": 0, "y": 0},
              "commands": [{"type": "lamss.autonomy.LAMSS_DEPLOY", "group": "lamss::goby::pAcommsHandler_multiplex"},
                           {"type": "lamss.icex.TransmitSelection", "group": "icex_selection_request"},
                           {"type": "lamss.icex.VehicleTransmitSelection",
                            "group": "lamss::goby::pAcommsHandler_multiplex"}],
              "acomms": {"messages": ["lamss_status", "lamss_deploy", "tracking_result", "vehicle_transmit_selection",
                                      "view_point", "view_polygon", "view_seglist"],
                         "slots": [{"src": 1, "dest": -1, "rate": 0, "seconds": 15},
                                   {"src": 4, "dest": 1, "rate": 1, "seconds": 15}],
                         # driven by sea_dragon's lamss_icex_tracker
                         "network": [{"modem_id": 16, "name": "hydrohole", "type": "hydrohole",
                                      "netsim_network": "25khz"},
                                     {"modem_id": 10, "name": "h1", "type": "buoy"},
                                     {"modem_id": 11, "name": "h2", "type": "buoy"},
                                     {"modem_id": 12, "name": "h3", "type": "buoy"},
                                     {"modem_id": 13, "name": "h4", "type": "buoy"}]},
              # Macrura on its 25 kHz modem, which only the hydrohole hears
              "icex": {"slots_25khz": [{"src": 1, "dest": -1, "rate": 0, "seconds": 15},
                                       {"src": 4, "dest": 16, "rate": 1, "seconds": 15}],
                       "hydrohole": {"name": "hydrohole", "dx": 0, "dy": 0, "depth": 20},
                       "buoys": [{"name": "h1", "dx": 1400, "dy": -400, "transmit_depth": 90,
                                  "receive_shallow": 30, "receive_deep": 90},
                                 {"name": "h2", "dx": 480, "dy": 1550, "transmit_depth": 30,
                                  "receive_shallow": 30, "receive_deep": 90},
                                 {"name": "h3", "dx": -1380, "dy": 1100, "transmit_depth": 90,
                                  "receive_shallow": 30, "receive_deep": 90},
                                 {"name": "h4", "dx": -300, "dy": -1500, "transmit_depth": 30,
                                  "receive_shallow": 30, "receive_deep": 90}]}}
