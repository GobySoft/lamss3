# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Runs a Display Center program in its virtual environment, or says how to make that."""

import os
import sys
from pathlib import Path

from .venv import location, problem


def run(module, argv=None):
    argv = sys.argv[1:] if argv is None else argv
    program = Path(sys.argv[0]).name
    venv = location()
    reason = problem(venv)
    if reason:
        print(f"{program}: the Display Center's Python environment is not ready: {reason}.\n"
              f"Create it with `lamss dependencies install` or `lamss_display_venv` "
              f"(downloads Bokeh and websockets from PyPI).",
              file=sys.stderr)
        sys.exit(1)
    packages = str(Path(__file__).resolve().parents[1])
    pythonpath = os.environ.get("PYTHONPATH")
    os.environ["PYTHONPATH"] = packages + (os.pathsep + pythonpath if pythonpath else "")
    python = str(venv / "bin" / "python3")
    os.execv(python, [python, "-m", module, *argv])
