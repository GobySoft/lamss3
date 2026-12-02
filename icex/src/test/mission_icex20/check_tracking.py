# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""M3's tracking gate: lamss_icex_tracker's fixes of the vehicle (its veh<id>_track_<n>bcn node
reports, from three or more buoys) lie within TOLERANCE metres of where the vehicle reported itself
at the same time, in the median. Both come from the topside's goby_logger log of the newest run.
With --map, the tracker must also have drawn its ranges and fixes on goby_liaison's map:

    check_tracking.py <missions>/log/<instance> --tolerance 30 --count 5 [--map] [-l <proto lib>]...
"""

import argparse
import re
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

REPORT = re.compile(r"\| lamss::moos::NODE_REPORT \| lamss.core.LegacyNodeReport \| .+? \| (.*)$")
FEATURE = re.compile(r"\| goby::middleware::map::feature \| goby.middleware.protobuf.map.Feature \| .+? \| (.*)$")


def newest_run(instance_log: Path) -> Path:
    runs = sorted((d for d in instance_log.iterdir() if d.is_dir()), key=lambda d: d.stat().st_mtime)
    if not runs:
        sys.exit(f"no runs in {instance_log}")
    return runs[-1]


def log_lines(goby_file: Path, libs: list[str]) -> list[str]:
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "log.txt"
        command = ["goby_log_tool", "-i", str(goby_file), "-o", str(out), "--format", "DEBUG_TEXT"]
        for lib in libs:
            command += ["--load_shared_library", lib]
        subprocess.run(command, check=True, capture_output=True)
        return out.read_text(errors="replace").splitlines()


def map_layers(lines: list[str]) -> dict[str, int]:
    """How many active map features each layer received."""
    layers: dict[str, int] = {}
    for line in lines:
        m = FEATURE.search(line)
        layer = re.search(r'layer: "([^"]*)"', m.group(1)) if m else None
        if layer and "active: false" not in m.group(1):
            layers[layer.group(1)] = layers.get(layer.group(1), 0) + 1
    return layers


def node_reports(lines: list[str]) -> list[dict]:
    reports = []
    for line in lines:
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
    parser.add_argument("--map", action="store_true", help="also require the tracker's map features")
    parser.add_argument("-l", "--load_shared_library", action="append", default=[])
    args = parser.parse_args()

    run = newest_run(args.instance_log)
    logs = sorted(f for f in (run / args.topside / "main").glob(f"{args.topside}_*.goby")
                  if not f.name.endswith("_latest.goby"))
    if not logs:
        sys.exit(f"no goby_logger log in {run / args.topside / 'main'}")
    lines = log_lines(logs[0], args.load_shared_library)
    reports = node_reports(lines)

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
    if median > args.tolerance:
        return 1
    if args.map:
        layers = map_layers(lines)
        print(f"map features: {layers.get('ICEX ranges', 0)} ranges, {layers.get('ICEX fixes', 0)} fixes")
        # a range per buoy that heard the vehicle, and a fix each time more buoys had
        if layers.get("ICEX ranges", 0) < 3 * args.count or layers.get("ICEX fixes", 0) < args.count:
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
