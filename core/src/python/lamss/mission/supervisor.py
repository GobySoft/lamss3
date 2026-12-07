# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Starts, watches and stops one instance's supervisord."""

from __future__ import annotations

import os
import signal
import socket
import subprocess
import sys
import time
from dataclasses import dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Collection, Optional, Sequence

from .. import style
from .errors import MissionError
from .render import HTTP_URL, Layout, http_endpoint, short_socket_dir

GOOD = "RUNNING"
STARTING = ("STARTING", "BACKOFF")


@dataclass(frozen=True)
class ProgramState:
    name: str
    state: str
    description: str


def supervisorctl(layout: Layout, *args: str, capture: bool = True) -> subprocess.CompletedProcess:
    return subprocess.run(["supervisorctl", "-s", f"unix://{layout.socket}", *args],
                          capture_output=capture, text=True)


def states(layout: Layout) -> Optional[list[ProgramState]]:
    """Every program's state, or None when supervisord is not answering."""
    if not layout.socket.exists():
        return None
    result = supervisorctl(layout, "status")
    if "refused connection" in result.stdout + result.stderr or "no such file" in result.stdout + result.stderr:
        return None
    out = []
    for line in result.stdout.splitlines():
        parts = line.split(None, 2)
        if len(parts) >= 2:
            out.append(ProgramState(parts[0], parts[1], parts[2] if len(parts) > 2 else ""))
    return out


def unexpected_exits(layout: Layout) -> list[str]:
    """supervisord's log lines for programs that ended on their own (a stop logs `stopped:`)."""
    log = layout.run / "log" / "supervisord.log"
    if not log.is_file():
        return []
    return [line.strip() for line in log.read_text(errors="replace").splitlines()
            if " exited: " in line or " gave up: " in line]


def supervisord_pid(layout: Layout) -> Optional[int]:
    try:
        pid = int(layout.pidfile.read_text().strip())
        os.kill(pid, 0)
        return pid
    except (OSError, ValueError):
        return None


def running(layout: Layout) -> bool:
    return supervisord_pid(layout) is not None and states(layout) is not None


def prepare(layout: Layout, subsystems: Sequence[tuple[str, str]]) -> Path:
    """Creates the run directories and a new timestamped log directory, linked as run/log."""
    layout.run.mkdir(parents=True, exist_ok=True)
    # a subsystem's socket can need the short directory when supervisord's own does not
    short_socket_dir().mkdir(mode=0o700, parents=True, exist_ok=True)
    stamp = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H-%M-%SZ")
    log_dir = layout.logs / stamp
    log_dir.mkdir(parents=True, exist_ok=True)
    link = layout.run / "log"
    if link.is_symlink() or link.exists():
        link.unlink()
    link.symlink_to(os.path.relpath(log_dir, layout.run))
    for platform, subsystem in subsystems:
        layout.subsystem_run(platform, subsystem).mkdir(parents=True, exist_ok=True)
        layout.subsystem_log(platform, subsystem).mkdir(parents=True, exist_ok=True)
    return log_dir


def http_url_of(cruise: dict) -> str:
    """The address of supervisord's web page for a mission."""
    address, port = http_endpoint(cruise)
    host = socket.gethostname() if address in ("*", "0.0.0.0", "") else address
    return f"http://{host}:{port}/"


def record_http_url(layout: Layout, cruise: dict) -> str:
    """The address of supervisord's web page for this launch, recorded for `status`."""
    url = http_url_of(cruise)
    (layout.run / HTTP_URL).write_text(url + "\n")
    return url


def http_url(layout: Layout) -> Optional[str]:
    """The address of supervisord's web page for this instance, as its launch recorded it."""
    path = layout.run / HTTP_URL
    return path.read_text().strip() if path.is_file() else None


def _finished(layout: Layout, state: ProgramState, finishes: Collection[str]) -> bool:
    """Whether `state` is one of the programs that end on their own (named in `finishes`), ended
    with an expected exit status."""
    name = state.name.split(":")[-1]
    if state.state != "EXITED" or name not in finishes:
        return False
    exits = [line for line in unexpected_exits(layout) if f" exited: {name} " in line]
    return bool(exits) and all("; expected)" in line for line in exits)


def wait_running(layout: Layout, timeout: float, process: Optional[subprocess.Popen] = None,
                 finishes: Collection[str] = ()) -> list[ProgramState]:
    """Waits until every program is RUNNING, or has finished if it is one of `finishes`; raises
    MissionError when one fails or time runs out."""
    deadline = time.monotonic() + timeout
    last: Optional[list[ProgramState]] = None
    while time.monotonic() < deadline:
        if process is not None and process.poll() is not None:
            raise MissionError(f"supervisord exited with status {process.returncode}; see "
                               f"{layout.run / 'log' / 'supervisord.log'}")
        last = states(layout)
        if last:
            failed = [s for s in last
                      if s.state not in (GOOD,) + STARTING and not _finished(layout, s, finishes)]
            if failed:
                raise MissionError("not running: " + ", ".join(f"{s.name} {s.state}" for s in failed)
                                   + f" (logs in {layout.run / 'log'})")
            if all(s.state == GOOD or _finished(layout, s, finishes) for s in last):
                return last
        time.sleep(0.25)
    pending = ", ".join(f"{s.name} {s.state}" for s in last or [] if s.state != GOOD) or "supervisord"
    raise MissionError(f"not RUNNING after {timeout:g} s: {pending}")


def start(layout: Layout, conf: Path, timeout: float, finishes: Collection[str] = ()) -> list[ProgramState]:
    if running(layout):
        raise MissionError(f"{layout.instance} is already running; `lamss mission stop {layout.instance}` first")
    if layout.socket.exists():
        layout.socket.unlink()
    result = subprocess.run(["supervisord", "-c", str(conf)], capture_output=True, text=True)
    if result.returncode != 0:
        raise MissionError(f"supervisord failed: {(result.stderr or result.stdout).strip()}")
    try:
        return wait_running(layout, timeout, finishes=finishes)
    except MissionError:
        stop(layout)
        raise


def run_foreground(layout: Layout, conf: Path, timeout: float, finishes: Collection[str] = ()) -> int:
    """Runs supervisord in the foreground, prints a line once every program is RUNNING, and stops
    it on SIGINT or SIGTERM; the readiness line is what test fixtures wait for."""
    if running(layout):
        raise MissionError(f"{layout.instance} is already running; `lamss mission stop {layout.instance}` first")
    if layout.socket.exists():
        layout.socket.unlink()
    process = subprocess.Popen(["supervisord", "-n", "-c", str(conf)])
    stopping = False

    def forward(signum, frame):
        nonlocal stopping
        stopping = True
        if process.poll() is None:
            process.send_signal(signal.SIGTERM)

    signal.signal(signal.SIGINT, forward)
    signal.signal(signal.SIGTERM, forward)
    try:
        programs = wait_running(layout, timeout, process, finishes)
        print("lamss mission: " + style.good(f"{layout.instance}: all {len(programs)} processes RUNNING"),
              flush=True)
    except MissionError as e:
        interrupted = stopping
        if not interrupted:
            forward(None, None)
        process.wait()
        if not interrupted:
            # after supervisord's shutdown lines, so a fixture's log tail still shows which process failed
            style.print_error("lamss mission", e)
        return 1
    while True:
        try:
            return process.wait()
        except KeyboardInterrupt:
            forward(None, None)


def stop(layout: Layout, timeout: float = 60) -> bool:
    """Shuts supervisord down (which stops every program) and waits for it to exit."""
    pid = supervisord_pid(layout)
    if pid is None:
        return False
    supervisorctl(layout, "shutdown")
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            os.kill(pid, 0)
        except OSError:
            return True
        time.sleep(0.2)
    os.kill(pid, signal.SIGKILL)
    return True


def find_running(missions_dirs: Sequence[Path]) -> list[Layout]:
    """Layouts of every instance whose supervisord is alive, in the given toolboxes."""
    out = []
    for missions in missions_dirs:
        run = missions / "run"
        if not run.is_dir():
            continue
        for d in sorted(run.iterdir()):
            layout = Layout(missions.parent.parent, Path(), missions, d.name)
            if supervisord_pid(layout) is not None:
                out.append(layout)
    return out
