# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Camp following, from the vehicle's main subsystem in the newest run: pICEXNav posted at least
COUNT camp fixes (CAMP_FIX) from the tracking range, and pLamssMissionManager moved the op region
(OPREGION_UPDATE, the cruise's op box) and the homing point (HOMING_X/Y, the camp plus the abort
offset) with the camp, to within TOLERANCE metres. The camp is extrapolated to each post's time from
the last fix as pLamssMissionManager does, with the drift averaged over the last ten fixes. With
--ice-draft, the vehicle's altitude (NAV_ALTITUDE) must be the range up to the ice: its depth less
its altitude, below 5 m, is within the draft's range in the median. Reads pLogger's .alog:

    check_camp.py <missions>/log/<instance> --op-box -5000,-5000:-5000,5000:5000,5000:5000,-5000
                  --abort-offset 50,50 [--count 3] [--tolerance 3] [--min-shift 20] [--ice-draft 2.5,3.5]
                  [--vehicle macrura]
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


def entries(alog: Path, variables: set[str]) -> tuple[float, list[tuple[float, str, str]]]:
    """The log's start (UNIX seconds) and its entries for `variables`, times made absolute."""
    start = 0.0
    out = []
    for line in alog.read_text(errors="replace").splitlines():
        if line.startswith("%% LOGSTART"):
            start = float(line.split()[2])
        m = ENTRY.match(line)
        if m and m.group(2) in variables:
            out.append((start + float(m.group(1)), m.group(2), m.group(4).strip()))
    return start, out


def field(text: str, name: str) -> float:
    m = re.search(rf"\b{name}: (\S+)", text)
    if not m:
        raise ValueError(f"no {name} in {text!r}")
    return float(m.group(1))


def points(spec: str) -> list[tuple[float, float]]:
    m = re.search(r"pts=\{([^}]*)\}", spec)
    if not m:
        raise ValueError(f"no pts in {spec!r}")
    return [tuple(float(v) for v in p.split(",")) for p in m.group(1).split(":")]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("instance_log", type=Path)
    parser.add_argument("--op-box", required=True, help="x,y:x,y:... as the cruise's op_box")
    parser.add_argument("--abort-offset", required=True, help="x,y")
    parser.add_argument("--count", type=int, default=3)
    parser.add_argument("--tolerance", type=float, default=3.0)
    parser.add_argument("--min-shift", type=float, default=0.0,
                        help="the camp must have moved at least this far, for the check to mean anything")
    parser.add_argument("--ice-draft", help="min,max (m) of the ice's underside")
    parser.add_argument("--vehicle", default="macrura")
    args = parser.parse_args()

    op_box = [tuple(float(v) for v in p.split(",")) for p in args.op_box.split(":")]
    abort_dx, abort_dy = (float(v) for v in args.abort_offset.split(","))

    alogs = sorted((newest_run(args.instance_log) / args.vehicle / "main").glob("*/*.alog"))
    if not alogs:
        sys.exit(f"no pLogger log in {args.vehicle}'s main subsystem")
    start, log = entries(alogs[0], {"CAMP_FIX", "OPREGION_UPDATE", "HOMING_X", "HOMING_Y",
                                    "NAV_DEPTH", "NAV_ALTITUDE"})

    # (logged at, fix time, x, y), once per fix
    fixes = sorted({field(v, "time"): (t, field(v, "time"), field(v, "x"), field(v, "y"))
                    for t, k, v in log if k == "CAMP_FIX"}.values())
    print(f"{len(fixes)} camp fixes")
    if len(fixes) < args.count:
        return 1
    first_t, _, x0, y0 = fixes[0]

    def camp_at(t: float) -> tuple[float, float]:
        known = [f for f in fixes if f[0] <= t]
        velocities = [((b[2] - a[2]) / (b[1] - a[1]), (b[3] - a[3]) / (b[1] - a[1]))
                      for a, b in zip(known, known[1:])][-10:]
        vx = sum(v[0] for v in velocities) / len(velocities) if velocities else 0.0
        vy = sum(v[1] for v in velocities) / len(velocities) if velocities else 0.0
        _, fix_time, x, y = known[-1]
        return x + vx * (t - fix_time), y + vy * (t - fix_time)

    failures = []

    # the op region is posted from a camp position extrapolated by the filtered drift; compare with
    # the latest fix before it, which the tolerance covers
    regions = [(t, points(v)) for t, k, v in log if k == "OPREGION_UPDATE" and t > first_t]
    if len(regions) < 2:
        failures.append(f"{len(regions)} op region updates after the first camp fix, not 2 or more")
    else:
        t, poly = regions[-1]
        cx, cy = camp_at(t)
        shift = (cx - x0, cy - y0)
        expected = [(x + shift[0], y + shift[1]) for x, y in op_box]
        error = max(max(abs(px - ex), abs(py - ey)) for (px, py), (ex, ey) in zip(poly, expected))
        moved = (shift[0] ** 2 + shift[1] ** 2) ** 0.5
        print(f"op region at {t - start:.0f} s: camp moved {shift[0]:.1f}, {shift[1]:.1f} m; "
              f"op region off by up to {error:.1f} m")
        if moved < args.min_shift:
            failures.append(f"the camp moved {moved:.1f} m, less than {args.min_shift} m")
        if len(poly) != len(op_box) or error > args.tolerance:
            failures.append("the op region did not follow the camp")

    homing_x = [(t, float(v)) for t, k, v in log if k == "HOMING_X" and t > first_t]
    homing_y = [(t, float(v)) for t, k, v in log if k == "HOMING_Y" and t > first_t]
    if not homing_x or not homing_y:
        failures.append("no homing point after the first camp fix")
    else:
        t = homing_x[-1][0]
        cx, cy = camp_at(t)
        dx, dy = homing_x[-1][1] - cx - abort_dx, homing_y[-1][1] - cy - abort_dy
        print(f"homing point off the camp plus abort offset by {dx:.1f}, {dy:.1f} m")
        if max(abs(dx), abs(dy)) > args.tolerance:
            failures.append("the homing point did not follow the camp")

    if args.ice_draft:
        low, high = (float(v) for v in args.ice_draft.split(","))
        depth = None
        drafts = []
        for _, k, v in log:
            if k == "NAV_DEPTH":
                depth = float(v)
            elif k == "NAV_ALTITUDE" and depth is not None and depth > 5:
                drafts.append(depth - float(v))
        if not drafts:
            failures.append("no altitude below 5 m")
        else:
            draft = statistics.median(drafts)
            print(f"ice draft from depth less altitude: median {draft:.1f} m over {len(drafts)} samples")
            if not low <= draft <= high:
                failures.append(f"the altitude is not to the ice ({low}-{high} m)")

    for failure in failures:
        print(f"FAIL: {failure}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
