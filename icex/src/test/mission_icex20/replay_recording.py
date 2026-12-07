#!/usr/bin/env python3
# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Replays a recorded ICEX20 session from stand-in converted logs: the logs an icex20 simulation
recorded are put where `lamss data convert` would have written the session's, in a cache of their
own, and `lamss mission replay icex20 <variant> --check` plays them. The check passes when each
subsystem was sent every message of its log again, the vehicle's log aligned to the session."""

import argparse
import os
import shutil
import sys
import tempfile
from pathlib import Path

from lamss.mission import recording as recordings
from lamss.mission.cli import load_registry, main
from lamss.mission.replaytest import newest_log
from lamss.mission.resolve import resolve


def main_(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path, help="the simulation's log directory (<missions>/log/<instance>/<run>), "
                                             "or its run directory")
    p.add_argument("--variant", default="fixed_h2_updated")
    p.add_argument("--instance", required=True)
    p.add_argument("--rate", default="2")
    p.add_argument("--check-timeout", default="240")
    args = p.parse_args(argv)
    source = args.source / "log" if (args.source / "log").is_dir() else args.source
    recording = recordings.of(resolve(load_registry(), "icex20", args.variant, "replay"))
    with tempfile.TemporaryDirectory(prefix="icex20_recording_") as cache:
        for node in recording["nodes"]:
            log = newest_log(source / node["platform"] / "main")
            if log is None:
                sys.exit(f"{source} has no log of {node['platform']}/main")
            converted = recordings.converted_log(Path(cache), recording["archive"], node)
            converted.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(log, converted)
        os.environ["LAMSS_CRUISE_DATA_CACHE"] = cache
        return main(["replay", "icex20", args.variant, "--instance", args.instance, "--check",
                     "--rate", args.rate, "--check-timeout", args.check_timeout])


if __name__ == "__main__":
    sys.exit(main_())
