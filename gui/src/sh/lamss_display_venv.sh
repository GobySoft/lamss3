#!/bin/sh
# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The Display Center's virtual environment, for `lamss dependencies install`. That runs before
# `lamss build` installs lamss_display_venv, so this runs venv.py from the source tree.
set -eu
gui=$(cd "$(dirname "$0")/../.." && pwd)
root=$(cd "$gui/.." && pwd)
exec python3 "$gui/src/python/lamss_display/venv.py" --venv "${LAMSS_DISPLAY_VENV:-$root/build/gui-venv}"
