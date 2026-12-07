# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""`lamss mission replay --check`: after the recordings have played, every message a subsystem
recorded must have been published to it again, on the group its replay maps it to, in the same
order and, but for the times that goby_playback shifts, unchanged. Where components run again on
the recording, their own messages may come in between."""

from __future__ import annotations

import re
import subprocess
import tempfile
from dataclasses import dataclass, field
from datetime import datetime, timezone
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
    # seconds since 1970 when logged, if goby_log_tool printed it
    time: Optional[float] = field(default=None, compare=False)


def _logged_at(text: str) -> Optional[float]:
    for fmt in ("%Y-%b-%d %H:%M:%S.%f", "%Y-%b-%d %H:%M:%S"):
        try:
            return datetime.strptime(text.strip(), fmt).replace(tzinfo=timezone.utc).timestamp()
        except ValueError:
            continue
    return None


def played_from(entries: Sequence[Entry], offset: float) -> list[Entry]:
    """The entries goby_playback plays with `start_from_offset` `offset`: those from the first
    entry's time plus `offset` on."""
    if offset <= 0 or not entries or entries[0].time is None:
        return list(entries)
    start = entries[0].time + offset
    return [e for e in entries if e.time is None or e.time >= start]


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
                entries.append(Entry(parts[1], parts[2], parts[4], _logged_at(parts[3])))
        return entries


def mapped(group: str, group_map: dict[str, str]) -> str:
    """The group goby_playback publishes a recorded `group` on: the first `group_map` regex that
    matches it, its format's $& and $n replaced (ECMAScript syntax)."""
    for regex, format in group_map.items():
        m = re.fullmatch(regex, group)
        if m:
            return re.sub(r"\$(&|\d)", lambda r: m.group(0 if r.group(1) == "&" else int(r.group(1))) or "",
                          format)
    return group


def _subsequence(want: Sequence[tuple[str, str, str]], got: Sequence[tuple[str, str, str]]) -> int:
    """How many of `want` are found in `got` in order."""
    found = 0
    for g in got:
        if found < len(want) and g == want[found]:
            found += 1
    return found


def compare(recorded: Sequence[Entry], replayed: Sequence[Entry], shifted: bool,
            group_regex: str = ".*", group_map: Optional[dict[str, str]] = None,
            others: bool = False) -> tuple[int, list[str]]:
    """How many recorded messages of the groups played (`group_regex`) were compared, and how the
    replayed ones differ from them. With `others`, apps that run on the replay publish on some of
    these groups too, so the recorded messages need only be found among the replayed ones, in order."""
    def key(e: Entry, group: str) -> tuple[str, str, str]:
        return group, e.type, EPOCH_TIME.sub("T", e.text) if shifted else e.text

    played = [(e, mapped(e.group, group_map or {})) for e in recorded
              if re.fullmatch(group_regex, e.group) and not OWN_TRAFFIC.fullmatch(e.group)]
    groups = {g for _, g in played}
    problems = []
    for group in sorted(groups):
        want_entries = [e for e, g in played if g == group]
        got_entries = [e for e in replayed if e.group == group]
        want = [key(e, group) for e in want_entries]
        got = [key(e, group) for e in got_entries]
        if others:
            found = _subsequence(want, got)
            if found < len(want):
                problems.append(f"{group}: {len(want)} recorded, {len(got)} replayed, message "
                                f"{found + 1} not replayed in order")
                continue
        elif want != got:
            first = next((i for i, (w, g) in enumerate(zip(want, got)) if w != g), min(len(want), len(got)))
            problems.append(f"{group}: {len(want)} recorded, {len(got)} replayed, first difference at "
                            f"message {first + 1}")
            continue
        # every recorded time that was shifted reads differently replayed
        texts = {g.text for g in got_entries}
        if shifted and any(EPOCH_TIME.search(w.text) and w.text in texts for w in want_entries):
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
            derived = replay.derived()
            shifted = derived["shift"]
            others = any(type(c).replay_outputs is not None for c in subsystem.components)
            recorded = played_from(read_log(Path(replay.params["log"]), libraries),
                                   replay.params["start_from_offset"])
            count, problems = compare(recorded, read_log(replayed_file, libraries), shifted,
                                      replay.params["group_regex"], derived["group_map"], others)
            if problems:
                lines += [f"FAILED {where}: {p}" for p in problems]
            else:
                lines.append(f"ok {where}: {count} recorded messages replayed"
                             + (" with their times shifted" if shifted else " unchanged"))
    return lines
