# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""M3's acceptance: HydroMAN's error under the ice, its solution (HYDROMAN_NAV_DATA, on the
vehicle's main subsystem) less where the vehicle was (TRUE_X/Y, from its frontseat simulator), while
deeper than 5 m. With the tracking range's corrections the error stays below BOUND metres once the
first fix has arrived; without them it ends above GROWTH metres. Reads pLogger's .alog of the newest
run of each instance:

    check_acceptance.py --corrected <missions>/log/<instance> --uncorrected <missions>/log/<instance>
                        [--bound 25] [--growth 30] [--vehicle macrura]
"""

import argparse
import bisect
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


def alog(run: Path, vehicle: str, subsystem: str) -> Path:
    logs = sorted((run / vehicle / subsystem).glob("*/*.alog"))
    if not logs:
        sys.exit(f"no pLogger log in {run}'s {vehicle}/{subsystem}")
    return logs[0]


def entries(path: Path, variables: set[str]) -> list[tuple[float, str, str]]:
    """(UNIX time, variable, value) for `variables`."""
    start = 0.0
    out = []
    for line in path.read_text(errors="replace").splitlines():
        if line.startswith("%% LOGSTART"):
            start = float(line.split()[2])
        m = ENTRY.match(line)
        if m and m.group(2) in variables:
            out.append((start + float(m.group(1)), m.group(2), m.group(4).strip()))
    return out


def field(text: str, name: str) -> float:
    m = re.search(rf"\b{name}: (\S+)", text)
    if not m:
        raise ValueError(f"no {name} in {text!r}")
    return float(m.group(1))


def errors(instance_log: Path, vehicle: str) -> tuple[list[tuple[float, float]], float | None]:
    """(time, metres) of HydroMAN's error while submerged, and the time of the first track fix."""
    run = newest_run(instance_log)
    truth = {"TRUE_X": [], "TRUE_Y": []}
    for t, k, v in entries(alog(run, vehicle, "frontseat_sim"), set(truth)):
        truth[k].append((t, float(v)))
    times = {k: [t for t, _ in samples] for k, samples in truth.items()}

    def true_at(k: str, t: float) -> float | None:
        i = bisect.bisect_left(times[k], t)
        if i == 0 or i == len(times[k]):
            return None
        (t0, v0), (t1, v1) = truth[k][i - 1], truth[k][i]
        return v0 + (v1 - v0) * (t - t0) / (t1 - t0)

    out = []
    for _, _, v in entries(alog(run, vehicle, "main"), {"HYDROMAN_NAV_DATA"}):
        t, depth = field(v, "time"), field(v, "depth")
        x, y = true_at("TRUE_X", t), true_at("TRUE_Y", t)
        if depth > 5 and x is not None and y is not None:
            out.append((t, ((field(v, "x") - x) ** 2 + (field(v, "y") - y) ** 2) ** 0.5))
    fixes = [t for t, _, _ in entries(alog(run, vehicle, "nav"), {"TRACK_UPDATE"})]
    return out, min(fixes) if fixes else None


def summary(name: str, series: list[tuple[float, float]]) -> str:
    if not series:
        return f"{name}: no solution while submerged"
    values = [e for _, e in series]
    return (f"{name}: {series[-1][0] - series[0][0]:.0f} s submerged, error median "
            f"{statistics.median(values):.1f} m, max {max(values):.1f} m, last {values[-1]:.1f} m")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--corrected", type=Path, required=True)
    parser.add_argument("--uncorrected", type=Path, required=True)
    parser.add_argument("--bound", type=float, default=25.0)
    parser.add_argument("--growth", type=float, default=30.0)
    parser.add_argument("--vehicle", default="macrura")
    args = parser.parse_args()

    failures = []
    corrected, first_fix = errors(args.corrected, args.vehicle)
    uncorrected, _ = errors(args.uncorrected, args.vehicle)
    print(summary("corrected", corrected))
    print(summary("uncorrected", uncorrected))

    if first_fix is None:
        failures.append("HydroMAN took no fix from the tracking range")
    else:
        after = [e for t, e in corrected if t > first_fix]
        if not after:
            failures.append("no solution while submerged after the first fix")
        elif max(after) > args.bound:
            failures.append(f"with corrections the error reached {max(after):.1f} m, over {args.bound} m")
    if not uncorrected:
        failures.append("no uncorrected solution while submerged")
    elif uncorrected[-1][1] < args.growth:
        failures.append(f"without corrections the error ended at {uncorrected[-1][1]:.1f} m, "
                        f"under {args.growth} m")

    for failure in failures:
        print(f"FAIL: {failure}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
