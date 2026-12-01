#!/bin/bash
# Copyright 2011-2026 Massachusetts Institute of Technology
# SPDX-License-Identifier: GPL-3.0-or-later

hexdump "$1" -v -e '43/2 "%04X" "\n"'
