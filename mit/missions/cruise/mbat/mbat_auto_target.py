# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The mbat cruise with a broadband target running from launch, 1.8 km north-east of the datum."""

from lamss.mission import variant

from missions.cruise.mbat import Mbat

TARGET = {"x": 1500, "y": 1000, "depth": 5, "heading": 280, "speed": 2, "freq": 1000, "bandwidth": 1000,
          "spl": 140, "strength": 10}


@variant("auto_target")
class MbatAutoTarget(Mbat):
    params = {"target": TARGET}
