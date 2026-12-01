# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The mbat hycom gate: macrura's simulated CTD and ADCP published values from the HYCOM model,
read from the pLogger log of macrura's main subsystem in the newest run of an instance:

    check_ocean_model.py <missions>/log/<instance> [--min-samples 30]

The bounds are wide physical ones for Massachusetts Bay in December; values outside them mean the
model was read wrongly (fill values, scale factors, the wrong cell)."""

import argparse
import math
import sys
from pathlib import Path

from mission_logs import newest_run

BOUNDS = {"CTD_TEMPERATURE": (0.0, 20.0), "CTD_SALINITY": (28.0, 36.0),
          "CTD_SOUND_VELOCITY": (1440.0, 1520.0), "ADCP_CURRENT_X": (-2.0, 2.0),
          "ADCP_CURRENT_Y": (-2.0, 2.0)}


def alog_values(alog: Path) -> dict[str, list[float]]:
    values: dict[str, list[float]] = {name: [] for name in BOUNDS}
    for line in alog.read_text(errors="replace").splitlines():
        fields = line.split(maxsplit=3)
        if len(fields) == 4 and fields[1] in values:
            try:
                values[fields[1]].append(float(fields[3]))
            except ValueError:
                pass
    return values


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("instance_log", type=Path)
    parser.add_argument("--platform", default="macrura")
    parser.add_argument("--subsystem", default="main")
    parser.add_argument("--min-samples", type=int, default=30)
    args = parser.parse_args()

    directory = newest_run(args.instance_log) / args.platform / args.subsystem
    alogs = sorted(directory.rglob("*.alog"))
    if not alogs:
        sys.exit(f"no pLogger log in {directory}")
    values = alog_values(alogs[-1])

    failed = False
    for name, (low, high) in BOUNDS.items():
        samples = values[name]
        bad = [v for v in samples if math.isnan(v) or not low <= v <= high]
        summary = f"{len(samples)} samples" + (f", {min(samples):.3f} to {max(samples):.3f}" if samples else "")
        if len(samples) < args.min_samples or bad:
            failed = True
            print(f"FAIL {name}: {summary}; {len(bad)} outside [{low}, {high}]")
        else:
            print(f"ok   {name}: {summary}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
