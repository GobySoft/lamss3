# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Unicorn, Macrura's sister vehicle: the same setup with its own modem."""

from missions.platform.auv.propellor.bluefin21.macrura import Macrura


class Unicorn(Macrura):
    params = {"modem_id": 3}
