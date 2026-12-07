# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""The concept classes that mission trees subclass.

Mission classes are definitions: class attributes say what a cruise, platform or component is.
Calling a class with keyword arguments makes a spec that overrides parameters where it is listed,
e.g. ``components = [Logging(level="DEBUG")]``. `resolve` turns the classes into a tree of
resolved instances, one per use, whose `params` hold the merged values.
"""

from __future__ import annotations

from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Callable, ClassVar, Optional as Opt, Sequence, Union

from .errors import MissionError
from .recording import Recording

MODES = ("sim", "run", "replay")


class Concept:
    kind: ClassVar[str] = "concept"
    params: ClassVar[dict[str, Any]] = {}

    def __init__(self, name: Opt[str] = None, **overrides: Any):
        self._spec_name = name
        self._spec_overrides = overrides
        self._resolved = False

    # set on resolved instances by lamss.mission.resolve
    name: str
    path: str
    mode: str
    parent: Opt["Concept"]

    def to_dict(self) -> dict[str, Any]:
        """The merged parameters plus the children's dicts; all that templates see of a concept."""
        out: dict[str, Any] = {"name": self.name}
        out.update(self.params)  # type: ignore[arg-type]
        out.update(self.derived())
        return out

    def derived(self) -> dict[str, Any]:
        """Values computed from the merged parameters (lookups, arithmetic) for the templates."""
        return {}

    def __repr__(self) -> str:
        if getattr(self, "_resolved", False):
            return f"<{type(self).__name__} {self.path}>"
        args = ([repr(self._spec_name)] if self._spec_name else []) + [
            f"{k}={v!r}" for k, v in self._spec_overrides.items()]
        return f"{type(self).__name__}({', '.join(args)})"

    def __eq__(self, other: object) -> bool:
        if getattr(self, "_resolved", False) or not isinstance(other, Concept):
            return self is other
        return (type(self) is type(other) and self._spec_name == other._spec_name
                and self._spec_overrides == other._spec_overrides
                and _spec_extra(self) == _spec_extra(other))

    def __hash__(self) -> int:
        return id(self)


def _spec_extra(spec: Concept) -> Any:
    if isinstance(spec, Subsystem):
        return (spec._spec_components, spec._spec_mode)
    return None


@dataclass(frozen=True)
class Process:
    """One supervisord program. `command` is a Jinja2 template rendered with the context."""

    name: str
    command: str
    priority: Opt[int] = None
    autorestart: Union[bool, str] = "unexpected"
    startsecs: int = 1
    stopsignal: str = "TERM"
    environment: dict[str, str] = field(default_factory=dict)
    # answers Goby health requests, so a health monitor can expect it
    health: bool = False


@dataclass(frozen=True)
class OptionalRef:
    """A component that is left out, with a note, when no active toolbox defines it. `overrides`
    set its parameters when it is used, as `Component(param=...)` would."""

    ref: str
    overrides: dict[str, Any] = field(default_factory=dict, compare=False)


def optional(ref: str, **overrides: Any) -> OptionalRef:
    return OptionalRef(ref, overrides)


@dataclass(frozen=True)
class ModeChoice:
    """One entry of a component list that is `sim` in simulation, `run` at run time and `replay`
    when playing back a recording (None: left out)."""

    sim: Any = None
    run: Any = None
    replay: Any = None

    def __post_init__(self) -> None:
        if all(getattr(self, mode) is None for mode in MODES):
            raise MissionError(f"by_mode needs one of {', '.join(MODES)}")

    def for_mode(self, mode: str) -> Any:
        return getattr(self, mode)


def by_mode(sim: Any = None, run: Any = None, replay: Any = None) -> ModeChoice:
    return ModeChoice(sim, run, replay)


# a plug with one of these suffixes configures the program it is named after
PROCESS_PLUGS: dict[str, Callable[[str], Process]] = {
    ".moos.j2": lambda name: Process(name, f"{name} {{{{ files.moos }}}}"),
    ".pb.cfg.j2": lambda name: Process(name, f"{name} {name}.pb.cfg", health=True),
}


@dataclass(frozen=True)
class Plug:
    """A template rendered as `name` (the file `<name>.pb.cfg`, or a `<name>` block of a .moos plug)
    with `name` and `values` in its context as `plug`: one template for several instances of its
    program."""

    template: str
    name: str
    values: dict[str, Any] = field(default_factory=dict, hash=False)

    @property
    def output(self) -> str:
        suffix = next((s for s in PROCESS_PLUGS if self.template.endswith(s)), None)
        if suffix is None:
            raise MissionError(f"Plug {self.name}: {self.template} configures no program")
        return self.name + suffix[:-len(".j2")]


def plug_process(plug: Union[str, Plug]) -> Opt[Process]:
    """The process a plug configures, if any: pHelmIvP.moos.j2 runs pHelmIvP, gobyd.pb.cfg.j2 gobyd,
    and Plug("netsim_udp.pb.cfg.j2", "netsim_udp_b") netsim_udp as netsim_udp_b."""
    if isinstance(plug, Plug):
        program = plug_process(plug.template)
        if program is None:
            raise MissionError(f"Plug {plug.name}: {plug.template} configures no program")
        config = "{{ files.moos }}" if plug.output.endswith(".moos") else plug.output
        return Process(plug.name, f"{program.name} {config} {plug.name}", health=program.health)
    name = Path(plug).name
    for suffix, process in PROCESS_PLUGS.items():
        if name.endswith(suffix):
            return process(name[:-len(suffix)])
    return None


ComponentEntry = Union[type["Component"], "Component", str, OptionalRef, ModeChoice]


class Component(Concept):
    """Contributes processes, configuration templates and parameters to a subsystem."""

    kind = "component"
    requires: ClassVar[Sequence[Union[type["Component"], str]]] = []
    sim_only: ClassVar[bool] = False
    run_only: ClassVar[bool] = False
    # a replay feeds recorded traffic to what runs, so only components that cannot transmit,
    # command or simulate opt in; one listed in a by_mode(replay=...) entry or in a platform's
    # replay_components runs whatever this says
    in_replay: ClassVar[bool] = False
    # the groups a recording holds this component's output on, which a replay running it again
    # (`--rerun`) moves to lamss::replay::reference::<group>; None: it cannot be run on a recording
    replay_outputs: ClassVar[Opt[Sequence[str]]] = None
    # templates; *.moos.j2 and *.bhv.j2 plugs are assembled into the subsystem's
    # last.moos and <platform>__<subsystem>.bhv, any other plug is a file of its own
    plugs: ClassVar[Sequence[str]] = []
    # replace the process a plug configures (see plug_process) by name, or add one no plug configures
    processes: ClassVar[Sequence[Process]] = []
    # TCP/UDP ports this component needs, allocated per subsystem unless the subsystem's `ports`
    # parameter sets them: a list of names (from cruise.port_base) or {name: range} to draw from
    # cruise.port_ranges[range], e.g. {"liaison": "http"} keeps web pages away from MOOS's 9000s
    ports: ClassVar[Union[Sequence[str], dict[str, Opt[str]]]] = []

    subsystem: "Subsystem"

    def environment(self, paths: dict[str, Any]) -> dict[str, str]:
        """Variables for this subsystem's processes and its env.sh; `paths` is the context's."""
        return {}

    def test_endpoint(self, paths: dict[str, Any]) -> Opt[dict[str, Any]]:
        """`goby test` endpoint settings for this subsystem (e.g. {"zeromq": {...}}), if any."""
        return None

    def links(self) -> dict[str, str]:
        """Web pages this component serves, by label, printed when the mission is launched."""
        return {}

    def active_ports(self) -> Union[Sequence[str], dict[str, Opt[str]]]:
        """`ports`; override when the ports depend on the parameters or the mode."""
        return type(self).ports

    def active_processes(self) -> list[Process]:
        """The processes the active plugs configure, then those of `processes` that no plug does."""
        given = {p.name: p for p in self.processes}
        configured = [given.get(p.name, p) for p in map(plug_process, self.active_plugs()) if p]
        # a process of an inactive plug is left out with it
        named = {p.name for p in configured} | {p.name for p in map(plug_process, self.plugs) if p}
        return configured + [p for p in self.processes if p.name not in named]

    def active_plugs(self) -> list[Union[str, Plug]]:
        """`plugs`; override to make them depend on the parameters or mode."""
        return list(self.plugs)

    @property
    def platform(self) -> "Platform":
        return self.subsystem.platform


class Subsystem(Concept):
    """Part of a platform with its own processes and supervisord fragment (often its own computer)."""

    kind = "subsystem"
    params = {"host": "localhost", "ports": {}}

    def __init__(self, name: str, components: Sequence[ComponentEntry] = (),
                 mode: Opt[str] = None, **overrides: Any):
        if not name:
            raise MissionError("a Subsystem needs a name")
        if mode is not None and mode not in MODES:
            raise MissionError(f"Subsystem {name!r}: mode must be one of {MODES}, not {mode!r}")
        super().__init__(name, **overrides)
        self._spec_components = list(components)
        self._spec_mode = mode

    platform: "Platform"
    components: list[Component]
    allocated_ports: dict[str, int]

    def derived(self) -> dict[str, Any]:
        return {"ports": dict(self.allocated_ports)}

    def to_dict(self) -> dict[str, Any]:
        out = super().to_dict()
        out["component"] = {c.name: c.to_dict() for c in self.components}
        return out


class Platform(Concept):
    """A vehicle, ship, mooring or topside station. `components` go to the `main_subsystem`."""

    kind = "platform"
    params = {"type": "platform", "modem_id": None}
    components: ClassVar[Sequence[ComponentEntry]] = []
    sim_components: ClassVar[Sequence[ComponentEntry]] = []
    run_components: ClassVar[Sequence[ComponentEntry]] = []
    replay_components: ClassVar[Sequence[ComponentEntry]] = []
    subsystems: ClassVar[Sequence[Subsystem]] = [Subsystem("main")]
    main_subsystem: ClassVar[str] = "main"
    # dotted keys relative to the platform, e.g. {"subsystem.main.component.frontseat.publish_nav": False}
    overrides: ClassVar[dict[str, Any]] = {}

    resolved_subsystems: list[Subsystem]

    def to_dict(self) -> dict[str, Any]:
        out = super().to_dict()
        out["subsystem"] = {s.name: s.to_dict() for s in self.resolved_subsystems}
        return out


class Environment(Concept):
    """Bathymetry, sound speed, currents, ice and time window; only instantiated in simulation."""

    kind = "environment"
    # simulators of this environment, added to every platform subsystem named `subsystem`
    components: ClassVar[Sequence[ComponentEntry]] = []
    subsystem: ClassVar[str] = "sensor_sim"
    # simulators added to the main subsystem of every platform of a type, e.g. {"auv": [...]}
    platform_components: ClassVar[dict[str, Sequence[ComponentEntry]]] = {}
    # simulators added to every platform subsystem of a name, e.g. {"sensor_sim": [...]}
    subsystem_components: ClassVar[dict[str, Sequence[ComponentEntry]]] = {}


class Fleet(Concept):
    kind = "fleet"
    platforms: ClassVar[Sequence[Union[type[Platform], Platform, str]]] = []
    # dotted keys into the mission, e.g. {"platform.macrura.modem_id": 4}
    overrides: ClassVar[dict[str, Any]] = {}

    resolved_platforms: list[Platform]

    def to_dict(self) -> dict[str, Any]:
        out = super().to_dict()
        out["platforms"] = [p.name for p in self.resolved_platforms]
        return out


class Cruise(Concept):
    """Bounds a deployment: datum, region, acomms network, fleet and environment."""

    kind = "cruise"
    params = {"datum": {"lat": 0.0, "lon": 0.0}, "warp": 1, "port_base": 9000,
              "port_ranges": {"http": 50000, "supervisor": 51000},
              "supervisor": {"http_port": None, "http_address": "127.0.0.1"}}
    fleet: ClassVar[Union[type[Fleet], Fleet, str, None]] = None
    environment: ClassVar[Union[type[Environment], Environment, str, None]] = None
    overrides: ClassVar[dict[str, Any]] = {}
    # a recorded session this cruise (usually a variant of it) plays back in replay mode; its
    # parameters are a layer below the class's own `params`
    recording: ClassVar[Opt[Recording]] = None

    # None in run mode, which has no environment
    resolved_environment: Opt[Environment]


BASE_CLASSES: dict[str, type[Concept]] = {
    "cruise": Cruise,
    "fleet": Fleet,
    "platform": Platform,
    "subsystem": Subsystem,
    "component": Component,
    "environment": Environment,
}


def spec_class(entry: Any) -> Opt[type]:
    if isinstance(entry, type):
        return entry
    if isinstance(entry, Concept):
        return type(entry)
    return None


def entry_key(entry: Any) -> Any:
    """Identifies an entry of a component, platform or subsystem list across variants."""
    if isinstance(entry, Subsystem):
        return ("subsystem", entry._spec_name)
    if isinstance(entry, Concept):
        return (type(entry), entry._spec_name)
    if isinstance(entry, type):
        return (entry, None)
    if isinstance(entry, OptionalRef):
        return ("optional", entry.ref)
    if isinstance(entry, ModeChoice):
        return ("by_mode", *(entry_key(entry.for_mode(mode)) for mode in MODES))
    if isinstance(entry, Process):
        return ("process", entry.name)
    return ("value", entry)


def _matches(entry: Any, old: Any) -> bool:
    return entry_key(entry) == entry_key(old) or (isinstance(old, type) and spec_class(entry) is old)


def replace(entries: Sequence[Any], old: Any, new: Any) -> list[Any]:
    """`entries` with `new` in the place of `old` (a class, spec or name). Inside a `by_mode` entry
    only the mode whose entry matches is replaced."""
    out = list(entries)
    for i, entry in enumerate(out):
        if _matches(entry, old):
            out[i] = new
            return out
        if isinstance(entry, ModeChoice) and not isinstance(old, ModeChoice):
            current = [entry.for_mode(mode) for mode in MODES]
            replaced = [new if e is not None and _matches(e, old) else e for e in current]
            if replaced != current:
                out[i] = ModeChoice(*replaced)
                return out
    raise MissionError(f"replace: {old!r} is not in {out!r}")


def remove(entries: Sequence[Any], old: Any) -> list[Any]:
    """`entries` without `old` (a class, spec or name)."""
    out = [e for e in entries if not _matches(e, old)]
    if len(out) == len(entries):
        raise MissionError(f"remove: {old!r} is not in {list(entries)!r}")
    return out
