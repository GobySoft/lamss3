# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""`lamss mission replay --check`: after the recordings have played, every message a subsystem
recorded must have been published to it again, in the same order and, but for the times that
goby_playback shifts, unchanged."""

from __future__ import annotations

import re
import subprocess
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import Optional, Sequence

from .errors import MissionError
from .resolve import Mission

# the middleware's own traffic, which the replay's applications produce afresh
OWN_TRAFFIC = re.compile(r"goby::(health::|zeromq::_internal_|configuration$|terminate::|logger::|coroner).*")
# seconds since 1970 from 2001 to 2286, as protobuf debug text writes them
EPOCH_TIME = re.compile(r"(?<![\w.])1\d{9}(\.\d+)?(e\+09)?(?![\w.])")


@dataclass(frozen=True)
class Entry:
    group: str
    type: str
    text: str


def read_log(goby_file: Path, libraries: Sequence[str] = ()) -> list[Entry]:
    with tempfile.TemporaryDirectory() as d:
        out = Path(d) / "log.txt"
        command = ["goby_log_tool", "-i", str(goby_file), "-o", str(out), "--format", "DEBUG_TEXT"]
        for lib in libraries:
            command += ["--load_shared_library", lib]
        try:
            subprocess.run(command, check=True, capture_output=True, text=True)
        except FileNotFoundError:
            raise MissionError("--check needs goby_log_tool") from None
        except subprocess.CalledProcessError as e:
            raise MissionError(f"goby_log_tool could not read {goby_file}: {e.stderr.strip()}") from None
        entries = []
        for line in out.read_text(errors="replace").splitlines():
            parts = line.split(" | ", 4)
            if len(parts) == 5:
                entries.append(Entry(parts[1], parts[2], parts[4]))
        return entries


def compare(recorded: Sequence[Entry], replayed: Sequence[Entry], shifted: bool,
            group_regex: str = ".*") -> tuple[int, list[str]]:
    """How many recorded messages of the groups played (`group_regex`) were compared, and how the
    replayed ones differ from them."""
    def key(e: Entry) -> tuple[str, str, str]:
        return e.group, e.type, EPOCH_TIME.sub("T", e.text) if shifted else e.text

    played = [e for e in recorded
              if re.fullmatch(group_regex, e.group) and not OWN_TRAFFIC.fullmatch(e.group)]
    groups = {e.group for e in played}
    heard = [e for e in replayed if e.group in groups]
    problems = []
    for group in sorted(groups):
        want = [e for e in played if e.group == group]
        got = [e for e in heard if e.group == group]
        if [key(e) for e in want] != [key(e) for e in got]:
            first = next((i for i, (w, g) in enumerate(zip(want, got)) if key(w) != key(g)),
                         min(len(want), len(got)))
            problems.append(f"{group}: {len(want)} recorded, {len(got)} replayed, first difference at "
                            f"message {first + 1}")
        elif shifted and any(EPOCH_TIME.search(w.text) and w.text == g.text for w, g in zip(want, got)):
            problems.append(f"{group}: replayed with the recorded times")
    return len(played), problems


def newest_log(log_dir: Path) -> Optional[Path]:
    logs = sorted((f for f in log_dir.glob("*.goby") if not f.is_symlink()), key=lambda f: f.stat().st_mtime)
    return logs[-1] if logs else None


def check(mission: Mission, replay_log: Path, libraries: Sequence[str]) -> list[str]:
    """One line per played subsystem; the first word is `ok` or `FAILED`."""
    lines = []
    for platform in mission.platforms:
        for subsystem in platform.resolved_subsystems:
            replay = next((c for c in subsystem.components if c.name == "replay"), None)
            if replay is None or not replay.params["log"]:
                continue
            where = f"{platform.name}/{subsystem.name}"
            replayed_file = newest_log(replay_log / platform.name / subsystem.name)
            if replayed_file is None:
                lines.append(f"FAILED {where}: the replay logged nothing")
                continue
            shifted = replay.derived()["shift"]
            count, problems = compare(read_log(Path(replay.params["log"]), libraries),
                                      read_log(replayed_file, libraries), shifted,
                                      replay.params["group_regex"])
            if problems:
                lines += [f"FAILED {where}: {p}" for p in problems]
            else:
                lines.append(f"ok {where}: {count} recorded messages replayed"
                             + (" with their times shifted" if shifted else " unchanged"))
    return lines
