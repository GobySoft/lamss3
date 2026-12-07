# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compares the TrackingResults of lamss_icex_tracker run again on a recording (`lamss mission
replay --rerun tracker`) with those recorded, which the replay moved to
lamss::replay::reference::<group>; the topside's goby_logger log of the replay holds both.

Of each, the last result per vehicle and transmit time is kept, as the ICEX20 paper's recipe does,
and the two are paired by those. Both corrections are from the same navigation estimate, so the
distance between them is the distance between the two fixes.

    python3 -m lamss_icex.compare_tracking <missions>/log/<replay instance> [-l <proto lib>]...
        [--min-pairs N] [--max-median M] [--max-unpaired F] [--report report.md]
"""

from __future__ import annotations

import argparse
import math
import re
import statistics
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Optional, Sequence

from lamss.mission.replaytest import Entry, newest_log, read_log

GROUP = "lamss::goby::pAcommsHandler_multiplex"
REFERENCE = "lamss::replay::reference::"
TYPE = re.compile(r"lamss\.icex(\.protobuf)?\.TrackingResult$")
NUMBER = r"(-?[0-9.]+(?:e[-+]?\d+)?|-?nan|-?inf)"


@dataclass(frozen=True)
class Fix:
    dest: int
    tx_time: float
    dx: Optional[float]
    dy: Optional[float]
    stdev: Optional[float]

    @property
    def has_fix(self) -> bool:
        return self.dx is not None and self.dy is not None


def _field(text: str, name: str) -> Optional[float]:
    m = re.search(rf"(?<![\w.]){name}: {NUMBER}", text)
    return float(m.group(1)) if m else None


def parse(text: str) -> Optional[Fix]:
    tx_time, dest = _field(text, "vehicle_tx_time"), _field(text, "dest")
    if tx_time is None or dest is None:
        return None
    pos = re.search(r"vehicle_pos \{([^}]*)\}", text)
    inner = pos.group(1) if pos else ""
    return Fix(int(dest), tx_time, _field(inner, "dx"), _field(inner, "dy"), _field(inner, "x_stdev"))


def last_per_transmission(entries: Sequence[Entry], group: str) -> dict[tuple[int, float], Fix]:
    out: dict[tuple[int, float], Fix] = {}
    for e in entries:
        if e.group == group and TYPE.match(e.type):
            fix = parse(e.text)
            if fix:
                out[(fix.dest, round(fix.tx_time, 1))] = fix
    return out


@dataclass
class Comparison:
    rerun: dict[tuple[int, float], Fix]
    reference: dict[tuple[int, float], Fix]

    @property
    def paired(self) -> list[tuple[Fix, Fix]]:
        return [(self.rerun[k], self.reference[k]) for k in sorted(self.rerun.keys() & self.reference.keys())]

    @property
    def distances(self) -> list[float]:
        return [math.hypot(a.dx - b.dx, a.dy - b.dy) for a, b in self.paired if a.has_fix and b.has_fix]

    @property
    def fix_mismatch(self) -> int:
        """Pairs where only one side has a fix."""
        return sum(a.has_fix != b.has_fix for a, b in self.paired)

    @property
    def unpaired(self) -> float:
        """The share of transmissions only one side has a result for."""
        union = self.rerun.keys() | self.reference.keys()
        return len(union ^ (self.rerun.keys() & self.reference.keys())) / len(union) if union else 0.0


def compare(entries: Sequence[Entry], group: str = GROUP) -> Comparison:
    return Comparison(last_per_transmission(entries, group), last_per_transmission(entries, REFERENCE + group))


def report(c: Comparison, source: str) -> list[str]:
    d = sorted(c.distances)
    lines = [f"# Tracker re-run against the recording", "", f"Log: `{source}`", "",
             "| | re-run | recorded |", "|---|---|---|",
             f"| transmissions with a result | {len(c.rerun)} | {len(c.reference)} |",
             f"| of which with a fix | {sum(f.has_fix for f in c.rerun.values())} | "
             f"{sum(f.has_fix for f in c.reference.values())} |",
             f"| only on this side | {len(c.rerun.keys() - c.reference.keys())} | "
             f"{len(c.reference.keys() - c.rerun.keys())} |", "",
             f"Paired transmissions: {len(c.paired)}, with a fix on both sides: {len(d)}, "
             f"with a fix on one side only: {c.fix_mismatch}."]
    if d:
        p95 = d[min(len(d) - 1, math.ceil(0.95 * len(d)) - 1)]
        lines += ["", "Distance between the re-run fix and the recorded one (m):", "",
                  "| median | 95th percentile | max |", "|---|---|---|",
                  f"| {statistics.median(d):.3f} | {p95:.3f} | {d[-1]:.3f} |"]
    return lines


def topside_log(path: Path, topside: str) -> Path:
    """`path` itself if it is a file, else the topside's newest log of the newest run in it."""
    if path.is_file():
        return path
    runs = sorted((d for d in path.iterdir() if d.is_dir()), key=lambda d: d.stat().st_mtime)
    for run in reversed([path] + runs):
        log = newest_log(run / topside / "main")
        if log:
            return log
    sys.exit(f"no goby_logger log of {topside}/main in {path}")


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("log", type=Path, help="the replay's .goby file, its run directory or its instance's log directory")
    parser.add_argument("--topside", default="sea_dragon")
    parser.add_argument("--group", default=GROUP, help=f"the tracker's output group (default {GROUP})")
    parser.add_argument("-l", "--load_shared_library", action="append", default=[])
    parser.add_argument("--min-pairs", type=int, default=1,
                        help="fail unless this many transmissions have a fix on both sides")
    parser.add_argument("--max-median", type=float, help="fail if the median distance (m) is larger")
    parser.add_argument("--max-unpaired", type=float,
                        help="fail if a larger share of transmissions has a result on one side only")
    parser.add_argument("--report", type=Path, help="also write the report (Markdown) here")
    args = parser.parse_args(argv)

    log = topside_log(args.log, args.topside)
    c = compare(read_log(log, args.load_shared_library), args.group)
    lines = report(c, str(log))
    print("\n".join(lines))
    if args.report:
        args.report.write_text("\n".join(lines) + "\n")
    failures = []
    if len(c.distances) < args.min_pairs:
        failures.append(f"{len(c.distances)} transmissions with a fix on both sides, fewer than {args.min_pairs}")
    if args.max_median is not None and c.distances and statistics.median(c.distances) > args.max_median:
        failures.append(f"median distance {statistics.median(c.distances):.3f} m over {args.max_median} m")
    if args.max_unpaired is not None and c.unpaired > args.max_unpaired:
        failures.append(f"{c.unpaired:.0%} of transmissions have a result on one side only, over "
                        f"{args.max_unpaired:.0%}")
    for f in failures:
        print(f"FAILED: {f}", file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
