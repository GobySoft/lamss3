# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Where the Display Center's virtual environment is, and lamss_display_venv, which creates it."""

import argparse
import os
import subprocess
import sys
from pathlib import Path

REQUIREMENTS = Path(__file__).with_name("requirements.txt")
STAMP = "lamss-display-requirements.txt"
CONSTRAINTS = "lamss-display-constraints.txt"
# changing this remakes every existing environment
STAMP_VERSION = "# numpy pinned to the system's\n"


def stamp_text():
    return REQUIREMENTS.read_text() + STAMP_VERSION


def location():
    if os.environ.get("LAMSS_DISPLAY_VENV"):
        return Path(os.environ["LAMSS_DISPLAY_VENV"])
    if os.environ.get("LAMSS_ROOT"):
        return Path(os.environ["LAMSS_ROOT"]) / "build" / "gui-venv"
    return None


def problem(venv):
    """Why `venv` cannot run the Display Center, or None."""
    if venv is None:
        return "neither LAMSS_DISPLAY_VENV nor LAMSS_ROOT is set"
    if not (venv / "bin" / "python3").exists():
        return f"{venv} does not exist"
    stamp = venv / STAMP
    if not stamp.is_file() or stamp.read_text() != stamp_text():
        return f"{venv} is incomplete or was made for other requirements than {REQUIREMENTS}"
    return None


def create(venv):
    python = venv / "bin" / "python3"
    print(f"Creating {venv}", file=sys.stderr)
    # numpy, scipy and yaml from apt, so only Bokeh and websockets are downloaded
    if subprocess.run([sys.executable, "-m", "venv", "--clear", "--system-site-packages", str(venv)]).returncode:
        raise SystemExit("lamss_display_venv: cannot create a virtual environment (apt install python3-venv)")
    # left free, pip upgrades numpy past the one apt's scipy was built against
    numpy = subprocess.run([str(python), "-c", "import numpy; print(numpy.__version__)"],
                           capture_output=True, text=True)
    constraints = venv / CONSTRAINTS
    constraints.write_text(f"numpy=={numpy.stdout.strip()}\n" if numpy.returncode == 0 else "")
    print(f"Installing {REQUIREMENTS} into {venv}", file=sys.stderr)
    if subprocess.run([str(python), "-m", "pip", "install", "--quiet", "-r", str(REQUIREMENTS),
                       "-c", str(constraints)]).returncode:
        raise SystemExit("lamss_display_venv: pip install failed (it needs network access to PyPI)")
    check = subprocess.run([str(python), "-c", "import numpy, scipy.interpolate, yaml, bokeh, websockets"])
    if check.returncode:
        raise SystemExit("lamss_display_venv: the environment lacks a package; "
                         "apt install python3-numpy python3-scipy python3-yaml")
    (venv / STAMP).write_text(stamp_text())


def main(argv=None):
    parser = argparse.ArgumentParser(
        prog="lamss_display_venv",
        description="Create or update the Display Center's Python environment: a virtual environment "
                    "with Bokeh and websockets from PyPI (pinned in lamss_display/requirements.txt) "
                    "on top of apt's numpy, scipy and PyYAML.")
    parser.add_argument("--venv", type=Path, default=location(),
                        help="where to create it (default: $LAMSS_DISPLAY_VENV, else $LAMSS_ROOT/build/gui-venv)")
    args = parser.parse_args(argv)
    if args.venv is None:
        parser.error("give --venv, or set LAMSS_ROOT (source the lamss environment)")
    if problem(args.venv) is not None:
        create(args.venv)
    print(f"{args.venv} is ready for the Display Center")
    return 0


if __name__ == "__main__":
    sys.exit(main())
