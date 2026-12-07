# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""A recorded session of a cruise in the lamss-cruise-data archive, and what a mission needs to play
it back: which recorded node plays into which platform, when each node's log starts, and the
cruise parameters the session changes (datum, op box).

A cruise variant names one as its `recording`. Resolving puts the session's parameters and a
`recording` dictionary in the cruise's parameters, in every mode; `replay_sets` gives the `--set`
entries that play each node's converted log, as `lamss mission replay` uses them."""

from __future__ import annotations

from dataclasses import dataclass, field
from datetime import datetime, timezone
from pathlib import Path
from typing import TYPE_CHECKING, Any, Optional, Sequence

from .errors import MissionError

if TYPE_CHECKING:
    from .resolve import Mission


def _utc(text: str, what: str) -> datetime:
    try:
        t = datetime.fromisoformat(text.replace("Z", "+00:00"))
    except ValueError:
        raise MissionError(f"{what}: {text!r} is not an ISO 8601 time") from None
    if t.tzinfo is None:
        raise MissionError(f"{what}: {text!r} needs a time zone (e.g. +00:00)")
    return t.astimezone(timezone.utc)


@dataclass(frozen=True)
class RecordedNode:
    """One node's log: `node` and `session` as the archive names them (`raw/<node>/<session>/`),
    played into `platform` (default: a platform of the node's name) on `subsystem` (default: its
    main subsystem). `start` is when the log starts (UTC, ISO 8601, from the cruise's manifest).
    `label` is drawn beside the platform on the map, e.g. to say who stood in for it."""

    node: str
    session: str
    start: str
    platform: Optional[str] = None
    subsystem: Optional[str] = None
    label: Optional[str] = None


@dataclass(frozen=True)
class Recording:
    """A session of `archive` (a cruise in lamss-cruise-data), named by `session`, starting at
    `start` (UTC, ISO 8601) and lasting `duration` seconds, with the logs of `nodes`. `datum`,
    `op_box` and `params` are the cruise parameters that differ in this session."""

    archive: str
    session: str
    start: str
    duration: float
    nodes: Sequence[RecordedNode]
    datum: Optional[dict[str, float]] = None
    op_box: Optional[Sequence[Sequence[float]]] = None
    params: dict[str, Any] = field(default_factory=dict)

    def __post_init__(self) -> None:
        what = f"Recording {self.archive} {self.session}"
        if not self.nodes:
            raise MissionError(f"{what}: no nodes")
        object.__setattr__(self, "nodes", tuple(self.nodes))
        _utc(self.start, what)
        played = set()
        for n in self.nodes:
            _utc(n.start, f"{what}: node {n.node}")
            target = (n.platform or n.node, n.subsystem)
            if target in played:
                raise MissionError(f"{what}: two logs play into platform {target[0]}")
            played.add(target)
        if self.duration <= 0:
            raise MissionError(f"{what}: duration must be positive")
        if "recording" in self.params or {"datum", "op_box"} & set(self.params):
            raise MissionError(f"{what}: set datum and op_box as fields, not in params")

    def to_params(self) -> dict[str, Any]:
        """The cruise parameters this session sets, `recording` among them."""
        start = _utc(self.start, self.session)
        out = dict(self.params)
        if self.datum is not None:
            out["datum"] = dict(self.datum)
        if self.op_box is not None:
            out["op_box"] = [list(v) for v in self.op_box]
        out["recording"] = {
            "archive": self.archive, "session": self.session, "start": self.start,
            "duration": self.duration,
            "nodes": [{"node": n.node, "session": n.session, "start": n.start,
                       "platform": n.platform or n.node, "subsystem": n.subsystem, "label": n.label,
                       # seconds after the session's start that this log starts
                       "offset": (_utc(n.start, n.node) - start).total_seconds()}
                      for n in self.nodes]}
        return out


def of(mission: "Mission") -> Optional[dict[str, Any]]:
    """The mission's recording, as the cruise's `recording` parameter holds it, or None."""
    return mission.cruise.params.get("recording") or None


def subsystem_of(mission: "Mission", node: dict[str, Any]):
    platform = mission.platform(node["platform"])
    name = node["subsystem"] or platform.main_subsystem
    subsystem = next((s for s in platform.resolved_subsystems if s.name == name), None)
    if subsystem is None:
        raise MissionError(f"recording {node['node']}: platform {platform.name} has no subsystem "
                           f"{name} in {mission.mode} mode")
    return subsystem


def check(mission: "Mission") -> None:
    """Each recorded node plays into a platform and subsystem of the mission, which in replay mode
    has a replay component."""
    recording = of(mission)
    if recording is None:
        return
    for node in recording["nodes"]:
        try:
            subsystem = subsystem_of(mission, node)
        except MissionError as e:
            raise MissionError(f"recording {recording['archive']} {recording['session']}: {e}") from None
        if mission.mode == "replay" and not any(c.name == "replay" for c in subsystem.components):
            raise MissionError(f"recording {recording['session']}: {subsystem.path} has no replay "
                               f"component to play {node['node']}'s log")


def converted_log(cache: Path, archive: str, node: dict[str, Any]) -> Path:
    """Where `lamss data convert` writes a node's log."""
    return cache / archive / "converted" / node["session"] / f"{node['node']}.goby"


def replay_sets(mission: "Mission", cache: Path, start_from: float = 0,
                nodes: Optional[Sequence[dict[str, Any]]] = None) -> list[str]:
    """`--set` entries that play each recorded node's converted log (of `nodes` only, when given) in
    its subsystem, every log aligned to the session's start, `start_from` seconds into it."""
    recording = of(mission)
    if recording is None:
        raise MissionError(f"cruise {mission.name}{' variant ' + mission.variant if mission.variant else ''} "
                           f"names no recording")
    sets = []
    for node in recording["nodes"] if nodes is None else nodes:
        key = f"{subsystem_of(mission, node).path}.component.replay"
        sets += [f"{key}.log={converted_log(cache, recording['archive'], node)}",
                 f"{key}.start_from_offset={start_from - node['offset']:g}"]
    return sets
