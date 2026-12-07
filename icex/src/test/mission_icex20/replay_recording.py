#!/usr/bin/env python3
# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Replays a recorded ICEX20 session from stand-in converted logs. Core's example cruise runs for a
few seconds and its topside's goby_logger file is put, in a cache of its own, where
`lamss data convert` would have written each of the session's logs; then
`lamss mission replay icex20 <variant> --check` plays them. The check passes when each subsystem
was sent every message of its log again, each log aligned to the session's start."""

import argparse
import os
import shutil
import sys
import tempfile
import time
from pathlib import Path

from lamss.mission import recording as recordings
from lamss.mission import cli
from lamss.mission.replaytest import newest_log
from lamss.mission.resolve import resolve


def record(instance: str, seconds: float) -> Path:
    """The topside log of the example cruise run for `seconds`, on free ports."""
    probe = resolve(cli.load_registry(), "example")
    ports = cli._free_ports(probe, [])
    sets = [a for s in ports for a in ("--set", s)]
    if cli.main(["sim", "example", "--instance", instance, *sets]) != 0:
        sys.exit("the example cruise did not start")
    try:
        time.sleep(seconds)
    finally:
        cli.main(["stop", instance])
    root = cli.workspace.find_root()
    log = next((newest_log(t.missions / "run" / instance / "log" / "topside" / "main")
                for t in cli.workspace.toolboxes(root)
                if (t.missions / "run" / instance).is_dir()), None)
    if log is None:
        sys.exit(f"the example cruise ({instance}) logged nothing")
    return log


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--variant", default="fixed_h2_updated")
    p.add_argument("--instance", required=True)
    p.add_argument("--seconds", type=float, default=15, help="how long the stand-in log is")
    p.add_argument("--check-timeout", default="120")
    args = p.parse_args(argv)
    log = record(f"{args.instance}_source", args.seconds)
    recording = recordings.of(resolve(cli.load_registry(), "icex20", args.variant, "replay"))
    with tempfile.TemporaryDirectory(prefix="icex20_recording_") as cache:
        for node in recording["nodes"]:
            converted = recordings.converted_log(Path(cache), recording["archive"], node)
            converted.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(log, converted)
        os.environ["LAMSS_CRUISE_DATA_CACHE"] = cache
        return cli.main(["replay", "icex20", args.variant, "--instance", args.instance, "--check",
                         "--check-timeout", args.check_timeout])


if __name__ == "__main__":
    sys.exit(main())
