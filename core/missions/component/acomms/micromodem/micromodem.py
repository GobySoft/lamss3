# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Acomms through a WHOI Micro-Modem on a serial port, or a TCP server in front of one
(`tcp_address`), with the NVRAM settings in `nvram_cfg` sent at start-up."""

from lamss.mission import MissionError

from missions.component.acomms import Acomms


class MicromodemAcomms(Acomms):
    params = {"serial_port": None, "serial_baud": 19200, "tcp_address": None, "tcp_port": None,
              "nvram_cfg": ["BND,1", "IRE,1", "pwramp.txlevel,0"], "allowed_skew_ms": None}

    def derived(self):
        out = super().derived()
        if self.params["tcp_address"] is not None and self.params["tcp_port"] is None:
            raise MissionError(f"{self.path}: tcp_address needs tcp_port")
        return out
