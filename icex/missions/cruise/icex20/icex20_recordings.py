# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The six sessions of the UComms 2020 paper, from the 2020-03-icex20 cruise data, for
`lamss mission replay icex20 <variant>`. On 10 March no vehicle was in the water: a laptop at the
camp ran a MOOS community named macrura that drove one tracking buoy's modem at a fixed depth, so
macrura is that buoy, with the "updated" or "baseline" sound speed profile in the tracker. On
11 March macrura is the vehicle. Datums and start times are the manifest's."""

from lamss.mission import RecordedNode, Recording, variant

from missions.cruise.icex20 import Icex20

ARCHIVE = "2020-03-icex20"
DATUM_10_MARCH = {"lat": 71.17911, "lon": -142.40474}
DATUM_11_MARCH = {"lat": 71.17733, "lon": -142.40413}
BUOY_1 = "buoy h1 (modem at 90 m) as macrura"
BUOY_2 = "buoy h2 (modem at 30 m) as macrura"
# for a tracker re-run on the session (`--rerun tracker`)
MICRO_MODEMS = {"platform.sea_dragon.subsystem.main.component.icex_tracker.replay_driver_type":
                "DRIVER_WHOI_MICROMODEM"}


def session(topside, start, duration, datum, vehicle, vehicle_start, vehicle_node="macrura", label=None):
    return Recording(ARCHIVE, topside, start, duration, datum=datum, nodes=[
        RecordedNode("sea_dragon", topside, start),
        RecordedNode(vehicle_node, vehicle, vehicle_start, platform="macrura", label=label)])


def buoy_session(topside, start, duration, emulator, emulator_start, label):
    return session(topside, start, duration, DATUM_10_MARCH, emulator, emulator_start,
                   "macrura-emulator", label)


@variant("fixed_h1_updated")
class Icex20FixedH1Updated(Icex20):
    overrides = MICRO_MODEMS
    recording = buoy_session("20200310T173011", "2020-03-10T17:30:15+00:00", 3578.4,
                             "20200310T173014", "2020-03-10T17:30:14+00:00", BUOY_1)


@variant("fixed_h1_baseline")
class Icex20FixedH1Baseline(Icex20):
    overrides = MICRO_MODEMS
    recording = buoy_session("20200310T183215", "2020-03-10T18:32:19+00:00", 3511.0,
                             "20200310T183215", "2020-03-10T18:32:15+00:00", BUOY_1)


@variant("fixed_h2_updated")
class Icex20FixedH2Updated(Icex20):
    overrides = MICRO_MODEMS
    recording = buoy_session("20200310T204450", "2020-03-10T20:44:54+00:00", 3681.5,
                             "20200310T204506", "2020-03-10T20:45:05+00:00", BUOY_2)


@variant("fixed_h2_baseline")
class Icex20FixedH2Baseline(Icex20):
    overrides = MICRO_MODEMS
    recording = buoy_session("20200310T232646", "2020-03-10T23:26:49+00:00", 2669.1,
                             "20200310T232812", "2020-03-10T23:28:11+00:00", BUOY_2)


@variant("tethered")
class Icex20Tethered(Icex20):
    overrides = MICRO_MODEMS
    recording = session("20200311T184943", "2020-03-11T18:49:47+00:00", 7900.2, DATUM_11_MARCH,
                        "20200311T183227", "2020-03-11T18:32:26+00:00")


@variant("untethered")
class Icex20Untethered(Icex20):
    overrides = MICRO_MODEMS
    recording = session("20200311T230306", "2020-03-11T23:03:10+00:00", 15296.0, DATUM_11_MARCH,
                        "20200311T233013", "2020-03-11T23:30:12+00:00")
