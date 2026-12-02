# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""M3's tracking gate: lamss_icex_tracker's fixes of the vehicle (its veh<id>_track_<n>bcn node
reports, from three or more buoys) lie within TOLERANCE metres of where the vehicle reported itself
at the same time, in the median. Both come from the topside's goby_logger log of the newest run:

    check_tracking.py <missions>/log/<instance> --tolerance 30 --count 5 [-l <proto lib>]...
"""

import argparse
import re
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

REPORT = re.compile(r"\| lamss::moos::NODE_REPORT \| lamss.core.LegacyNodeReport \| .+? \| (.*)$")


def newest_run(instance_log: Path) -> Path:
    runs = sorted((d for d in instance_log.iterdir() if d.is_dir()), key=lambda d: d.stat().st_mtime)
    if not runs:
        sys.exit(f"no runs in {instance_log}")
    return runs[-1]


def node_reports(goby_file: Path, libs: list[str]) -> list[dict]:
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "log.txt"
        command = ["goby_log_tool", "-i", str(goby_file), "-o", str(out), "--format", "DEBUG_TEXT"]
        for lib in libs:
            command += ["--load_shared_library", lib]
        subprocess.run(command, check=True, capture_output=True)
        reports = []
        for line in out.read_text(errors="replace").splitlines():
            m = REPORT.search(line)
            if not m:
                continue
            fields = {k: v.strip('"') for k, v in re.findall(r'(\w+): ("[^"]*"|[-0-9.e]+|nan)', m.group(1))}
            if all(k in fields for k in ("name", "x", "y", "time")):
                reports.append({"name": fields["name"], "x": float(fields["x"]), "y": float(fields["y"]),
                                "time": float(fields["time"])})
        return reports


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("instance_log", type=Path)
    parser.add_argument("--tolerance", type=float, default=30.0)
    parser.add_argument("--count", type=int, default=5)
    parser.add_argument("--vehicle", default="macrura")
    parser.add_argument("--vehicle-id", type=int, default=4)
    parser.add_argument("--topside", default="sea_dragon")
    parser.add_argument("-l", "--load_shared_library", action="append", default=[])
    args = parser.parse_args()

    run = newest_run(args.instance_log)
    logs = sorted(f for f in (run / args.topside / "main").glob(f"{args.topside}_*.goby")
                  if not f.name.endswith("_latest.goby"))
    if not logs:
        sys.exit(f"no goby_logger log in {run / args.topside / 'main'}")
    reports = node_reports(logs[0], args.load_shared_library)

    vehicle = [r for r in reports if r["name"] == args.vehicle]
    track = re.compile(rf"veh{args.vehicle_id}_track_[3-9]bcn$")
    fixes = [r for r in reports if track.match(r["name"]) and r["x"] == r["x"]]
    if not vehicle or len(fixes) < args.count:
        sys.exit(f"{len(fixes)} fixes from three or more buoys and {len(vehicle)} {args.vehicle} reports; "
                 f"need {args.count} fixes")

    errors = []
    for fix in fixes:
        truth = min(vehicle, key=lambda r: abs(r["time"] - fix["time"]))
        errors.append(((fix["x"] - truth["x"]) ** 2 + (fix["y"] - truth["y"]) ** 2) ** 0.5)
    median = statistics.median(errors)
    print(f"{len(fixes)} fixes: median error {median:.1f} m, largest {max(errors):.1f} m")
    return 0 if median <= args.tolerance else 1


if __name__ == "__main__":
    sys.exit(main())
