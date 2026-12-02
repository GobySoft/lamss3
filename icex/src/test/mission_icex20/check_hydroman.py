# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""M3's navigation gate, from the vehicle's nav subsystem (HydroMAN) in the newest run: HydroMAN
took at least COUNT of the tracking range's fixes (iHydroMAN_Gateway's TRACK_UPDATE), its solution
was within TOLERANCE metres of them in the median (pHM_Manager's HYDROMAN_VS_TRACKER), and the ice
camp's drift reached pHM_DVLProcessor (ICECAMP_DRIFT, non-zero). Reads pLogger's .alog:

    check_hydroman.py <missions>/log/<instance> --count 3 --tolerance 10 [--vehicle macrura]
"""

import argparse
import re
import statistics
import sys
from pathlib import Path

ENTRY = re.compile(r"^(\d+\.\d+)\s+(\S+)\s+(\S+)\s+(.*)$")


def newest_run(instance_log: Path) -> Path:
    runs = sorted((d for d in instance_log.iterdir() if d.is_dir()), key=lambda d: d.stat().st_mtime)
    if not runs:
        sys.exit(f"no runs in {instance_log}")
    return runs[-1]


def entries(alog: Path, variable: str) -> list[str]:
    out = []
    for line in alog.read_text(errors="replace").splitlines():
        m = ENTRY.match(line)
        if m and m.group(2) == variable:
            out.append(m.group(4).strip())
    return out


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("instance_log", type=Path)
    parser.add_argument("--count", type=int, default=3)
    parser.add_argument("--tolerance", type=float, default=10.0)
    parser.add_argument("--vehicle", default="macrura")
    args = parser.parse_args()

    alogs = sorted((newest_run(args.instance_log) / args.vehicle / "nav").glob("*/*.alog"))
    if not alogs:
        sys.exit(f"no pLogger log in {args.vehicle}'s nav subsystem")
    alog = alogs[0]

    updates = entries(alog, "TRACK_UPDATE")
    differences = [float(v) for v in entries(alog, "HYDROMAN_VS_TRACKER")]
    drift = entries(alog, "ICECAMP_DRIFT")
    ydot = [float(m.group(1)) for d in drift if (m := re.search(r"vel_ydot: (\S+)", d))]
    print(f"{len(updates)} track updates; HydroMAN vs tracker median "
          f"{statistics.median(differences) if differences else float('nan'):.1f} m; "
          f"{len(drift)} camp drifts, last vel_ydot {ydot[-1] if ydot else float('nan'):.4f} m/s")

    if len(updates) < args.count or not differences:
        return 1
    if statistics.median(differences) > args.tolerance:
        return 1
    # the camp drifts towards 186°, so mostly south
    return 0 if ydot and ydot[-1] < 0 else 1


if __name__ == "__main__":
    sys.exit(main())
