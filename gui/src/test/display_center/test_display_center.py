# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The Display Center serves its page and relays plots from plot servers to web pages.

The check runs in the Display Center's virtual environment (lamss_display_venv), with pymoos from
the install prefix; without them it is skipped, as on CI, which has no network for PyPI."""

import os
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[4]
PACKAGES = ROOT / "gui" / "src" / "python"
CHECK = Path(__file__).with_name("check_display_center.py")


def environment():
    venv = Path(os.environ.get("LAMSS_DISPLAY_VENV", ROOT / "build" / "gui-venv"))
    prefix = Path(os.environ.get("LAMSS_PREFIX", ROOT / "build" / "usr"))
    paths = [str(PACKAGES), str(prefix / "lib" / "python3" / "dist-packages")]
    if os.environ.get("PYTHONPATH"):
        paths.append(os.environ["PYTHONPATH"])
    return venv / "bin" / "python3", dict(os.environ, PYTHONPATH=os.pathsep.join(paths))


def test_display_center_serves_and_relays_plots():
    python, env = environment()
    if not python.exists():
        pytest.skip(f"no Display Center environment at {python.parents[1]} (lamss_display_venv)")
    missing = subprocess.run([str(python), "-c", "import bokeh, websockets, pymoos"], env=env,
                             capture_output=True, text=True)
    if missing.returncode:
        pytest.skip("the Display Center environment cannot import bokeh, websockets and pymoos: "
                    + missing.stderr.strip().splitlines()[-1])
    result = subprocess.run([str(python), str(CHECK)], env=env, capture_output=True, text=True,
                            timeout=120)
    assert result.returncode == 0, result.stdout + result.stderr
    assert "display center check passed" in result.stdout
