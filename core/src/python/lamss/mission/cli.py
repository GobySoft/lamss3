# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""`python3 -m lamss.mission`, which `lamss mission` runs."""

from __future__ import annotations

import argparse
import fnmatch
import subprocess
import sys
import time
from pathlib import Path
from typing import Any, Optional, Sequence

import yaml

from .. import style
from . import graph, missiontest, oceandata, render, replaytest, supervisor, workspace
from . import recording as recordings
from .concept import MODES
from .errors import MissionError
from .registry import Registry
from .resolve import Mission, resolve
from .variant import variant_target


def load_registry() -> Registry:
    return Registry(workspace.toolboxes(workspace.find_root())).load()


def _node(mode: str) -> dict:
    return workspace.node_settings(workspace.find_root(), mode)


def _yaml(data: Any) -> str:
    return yaml.safe_dump(data, sort_keys=False, default_flow_style=False, allow_unicode=True)


def _mission_arguments(parser: argparse.ArgumentParser) -> None:
    parser.add_argument("cruise", help="cruise name (see `list`)")
    parser.add_argument("variant", nargs="?", help="variant name; combinations are variants of their own")
    parser.add_argument("--set", dest="sets", metavar="KEY=VALUE", action="append", default=[],
                        help="override a parameter, e.g. warp=10 or platform.auv.max_depth=50 (repeatable)")


def _names(text: str) -> list[str]:
    return [n.strip() for n in text.split(",") if n.strip()]


def _resolve(args: argparse.Namespace, mode: str) -> Mission:
    mission = resolve(load_registry(), args.cruise, args.variant, mode, args.sets, _node(mode))
    for note in mission.notes:
        style.print_note(note)
    return mission


def _inline(value: Any) -> str:
    return yaml.safe_dump([value], default_flow_style=True, width=1 << 16).strip()[1:-1]


def _at(mission: Mission, e: Any) -> str:
    where = mission.location_text(e.location)
    return f" ({where})" if where else ""


def explain(mission: Mission, key: str) -> str:
    value, layers = mission.explain(key)
    lines = [style.heading(key) + f" = {_inline(value)}"]
    width = max((len(e.source) for e in layers), default=0)
    assigned = [f"{e.key} = {_inline(e.value)}{'  <- wins' if e.wins else ''}" for e in layers]
    column = max((len(a) for a in assigned), default=0)
    for e, a in zip(layers, assigned):
        # pad the plain text first, so colour codes don't upset the alignment
        padded = f"{a:<{column}}".replace("  <- wins", style.good("  <- wins"))
        where = mission.location_text(e.location)
        where = style.note(where) if where else ""
        lines.append(f"  {e.kind:<8}  {e.source:<{width}}  {padded}  {where}".rstrip())
    return "\n".join(lines)


def explain_brief(mission: Mission, keys: Sequence[str]) -> str:
    """One line per key: its value and the source that wins."""
    rows = []
    for key in keys:
        value, layers = mission.explain(key)
        if key in mission.nodes or f"cruise.{key}" in mission.nodes:
            source = "; ".join(f"{e.kind} {e.source}{_at(mission, e)}" for e in layers
                               if e.kind != "class") + "; class " + _at(mission, layers[-1]).strip(" ()")
        else:
            winner = next((e for e in reversed(layers) if e.wins), layers[-1])
            source = f"{winner.kind}  {winner.source}{_at(mission, winner)}"
        rows.append((key, _inline(value), source))
    width = max((len(k) + len(v) for k, v, _ in rows), default=0) + 3
    # pad the plain text first, so colour codes don't upset the alignment
    return "\n".join(style.heading(k) + f"{f'{k} = {v}':<{width}}"[len(k):] + style.note(f"  <- {w}")
                     for k, v, w in rows)


def explanations(mission: Mission, patterns: Sequence[str], everything: bool) -> str:
    """Every layer for a plain key; one line per match for a pattern (`*`, `?`, `[...]`)."""
    if everything:
        return explain_brief(mission, mission.keys())
    out = []
    for pattern in patterns:
        if any(c in pattern for c in "*?["):
            matches = [k for k in mission.keys() if fnmatch.fnmatchcase(k, pattern)]
            if not matches:
                raise MissionError(f"no key matches {pattern!r}")
            out.append(explain_brief(mission, matches))
        else:
            out.append(explain(mission, pattern))
    return "\n".join(out)


def cmd_list(args: argparse.Namespace) -> int:
    registry = load_registry()
    cruises = registry.cruises()
    if args.cruise:
        mission = resolve(registry, args.cruise, args.variant, args.mode, node=_node(args.mode))
        for note in mission.notes:
            style.print_note(note)
        print(style.heading(mission.name + (f" {mission.variant}" if mission.variant else ""))
              + style.note(f" ({registry.toolbox_of(type(mission.cruise)).name}, {mission.mode})") + ": "
              f"fleet {mission.fleet.name}"
              + (f", environment {mission.environment.name}" if mission.environment else ""))
        recording = recordings.of(mission)
        if recording:
            print(f"  {style.heading('recording:')} {recording['archive']} {recording['session']}, "
                  f"{recording['start']}, {recording['duration'] / 60:.0f} min: "
                  + ", ".join(f"{n['node']} -> {n['platform']}" for n in recording["nodes"]))
        for p in mission.platforms:
            for s in p.resolved_subsystems:
                print(f"  {p.name}/{s.name}: {', '.join(c.name for c in s.components) or '-'}")
        if not args.variant:
            names = _applicable_variants(registry, mission)
            print(f"  {style.heading('variants:')} {', '.join(names) or '-'}")
        return 0
    if not cruises:
        print(style.attention("no cruises in the active toolboxes "
              f"({', '.join(t.name for t in registry.toolboxes) or 'none have a missions/ tree'})"))
        return 0
    width = max(len(n) for n in cruises)
    for name, cls in sorted(cruises.items()):
        try:
            variants = ", ".join(_applicable_variants(registry, resolve(registry, name, None, "sim", node=_node("sim"))))
        except MissionError as e:
            variants = f"(cannot resolve: {e})"
        print(f"{style.heading(f'{name:<{width}}')}  "
              f"{style.note(f'{registry.toolbox_of(cls).name:<12}')}  {variants}")
    return 0


def _applicable_variants(registry: Registry, mission: Mission) -> list[str]:
    used = {type(n) for n in mission.nodes.values()}
    names = []
    for name, classes in sorted(registry.variants().items()):
        if not any(issubclass(u, variant_target(c)) for c in classes for u in used):
            continue
        try:
            resolve(registry, mission.name, name, mission.mode, node=_node(mission.mode))
        except MissionError:
            continue
        names.append(name)
    return names


def cmd_show(args: argparse.Namespace) -> int:
    mission = _resolve(args, args.mode)
    if args.explain or args.explain_all:
        print(explanations(mission, args.explain, args.explain_all))
    else:
        print(_yaml(mission.to_dict()), end="")
    return 0


def _layout(args: argparse.Namespace, mission: Mission, suffix: Optional[str] = None) -> render.Layout:
    root = workspace.find_root()
    instance = args.instance or render.instance_name(mission.name, mission.variant, suffix)
    return render.layout_for(mission, root, workspace.prefix(root), instance)


def _generate(args: argparse.Namespace, mode: str, suffix: Optional[str] = None,
              sets: Sequence[str] = ()) -> tuple[Mission, render.Layout]:
    if mode == "run" and not args.platform:
        args.platform = [p for p in [workspace.node_platform(workspace.find_root())] if p]
    mission = resolve(load_registry(), args.cruise, args.variant, mode, list(args.sets) + list(sets),
                      _node(mode), rerun=getattr(args, "rerun", ()))
    for note in mission.notes:
        style.print_note(note)
    layout = _layout(args, mission, suffix)
    if getattr(args, "func", None) in (cmd_sim, cmd_run, cmd_replay, cmd_test) and not args.generate and supervisor.running(layout):
        raise MissionError(f"{layout.instance} is already running; `lamss mission stop {layout.instance}` first")
    if not getattr(args, "execute", False):
        render.generate(mission, layout, args.platform, args.subsystem)
        print(style.good(f"generated {layout.build}", sys.stderr), file=sys.stderr)
    elif not layout.supervisord_conf(mode).exists():
        raise MissionError(f"--execute: {layout.supervisord_conf(mode)} has not been generated")
    return mission, layout


def cmd_generate(args: argparse.Namespace) -> int:
    if args.explain:
        mission = _resolve(args, args.mode)
        print("\n".join(explain(mission, key) for key in args.explain))
        return 0
    _generate(args, args.mode)
    return 0


def launch(args: argparse.Namespace, mission: Mission, layout: render.Layout) -> int:
    selected = render.select(mission, args.platform, args.subsystem)
    supervisor.prepare(layout, [(s.platform.name, s.subsystem.name) for s in selected])
    url = supervisor.record_http_url(layout, mission.to_dict()["cruise"])
    conf = layout.supervisord_conf(mission.mode)
    finishes = {p.name for s in selected for c in s.subsystem.components for p in c.active_processes()
                if p.autorestart is False}
    if args.foreground:
        print(f"  web:     {style.command(url)}", flush=True)
        render.print_links(selected)
        return supervisor.run_foreground(layout, conf, args.wait, finishes)
    programs = supervisor.start(layout, conf, args.wait, finishes)
    print(style.good(f"{layout.instance}: {len(programs)} processes RUNNING"))
    print(f"  web:     {style.command(url)}")
    render.print_links(selected)
    print(f"  logs:    {(layout.run / 'log').resolve()}")
    print(f"  status:  {style.command(f'lamss mission status {layout.instance}')}")
    print(f"  stop:    {style.command(f'lamss mission stop {layout.instance}')}")
    return 0


def cmd_sim(args: argparse.Namespace) -> int:
    mission, layout = _generate(args, "sim")
    return 0 if args.generate else launch(args, mission, layout)


def cmd_run(args: argparse.Namespace) -> int:
    if not args.platform and not workspace.node_platform(workspace.find_root()):
        raise MissionError("run needs --platform, or platform: in .lamss/node.yml")
    mission, layout = _generate(args, "run")
    return 0 if args.generate else launch(args, mission, layout)


def recorded_logs(source: str, mission: Mission) -> list[str]:
    """`--set` entries that play, in each subsystem with a replay component, the newest goby_logger
    file that subsystem recorded in `source`: an instance's name, its run directory or that run
    directory's log directory."""
    log_dir = Path(source).expanduser()
    if not log_dir.is_dir():
        root = workspace.find_root()
        runs = [t.missions / "run" / source for t in workspace.toolboxes(root)]
        log_dir = next((r for r in runs if r.is_dir()), log_dir)
    if (log_dir / "log").is_dir():
        log_dir = log_dir / "log"
    if not log_dir.is_dir():
        raise MissionError(f"--from {source}: no such instance or directory")
    sets = []
    for platform in mission.platforms:
        for subsystem in platform.resolved_subsystems:
            if not any(c.name == "replay" for c in subsystem.components):
                continue
            log = replaytest.newest_log(log_dir / platform.name / subsystem.name)
            if log:
                sets.append(f"{subsystem.path}.component.replay.log={log}")
    if not sets:
        raise MissionError(f"--from {source}: {log_dir} has no goby_logger file of a subsystem "
                           f"that {mission.name} replays")
    return sets


def convert_recording(recording: dict[str, Any], cache: Path, force: bool) -> list[dict[str, Any]]:
    """Runs `lamss data convert` for each recorded node whose converted log is missing, or for
    every node with `force`, and returns the nodes that have a converted log. A node that does not
    convert is left out with a note, so that the rest of the session still plays."""
    archive = recording["archive"]
    nodes = [n for n in recording["nodes"]
             if force or not recordings.converted_log(cache, archive, n).is_file()]
    convert = [sys.executable, "-m", "lamss.data", "convert"]
    if nodes and subprocess.run(convert + ["--help"], capture_output=True).returncode != 0:
        missing = ", ".join(str(recordings.converted_log(cache, archive, n)) for n in nodes)
        raise MissionError(f"this lamss has no `lamss data convert` to convert {archive} "
                           f"{recording['session']} for replay (missing: {missing}); "
                           f"--from plays an instance's own logs")
    for n in nodes:
        command = convert + [archive, n["session"], "--node", n["node"]] + (["--force"] if force else [])
        print(style.note(f"lamss data convert {' '.join(command[4:])}", sys.stderr), file=sys.stderr,
              flush=True)
        status = subprocess.run(command).returncode
        if status != 0 or not recordings.converted_log(cache, archive, n).is_file():
            style.print_note(f"{n['node']} {n['session']} did not convert (lamss data convert exit status "
                             f"{status}), so {n['platform']} plays nothing")
    playable = [n for n in recording["nodes"] if recordings.converted_log(cache, archive, n).is_file()]
    if not playable:
        raise MissionError(f"none of the logs of {archive} {recording['session']} could be converted")
    return playable


def recording_logs(args: argparse.Namespace, mission: Mission) -> list[str]:
    """`--set` entries that play the converted logs of the variant's recording, converted first
    where needed."""
    recording = recordings.of(mission)
    if recording is None:
        named = [n for n, classes in sorted(mission.registry.variants().items())
                 if any(getattr(c, "recording", None) for c in classes)
                 and any(issubclass(type(mission.cruise), variant_target(c)) for c in classes)]
        raise MissionError(f"replay needs --from INSTANCE or a variant of {mission.name} with a "
                           f"recording" + (f" ({', '.join(named)})" if named else ""))
    cache = oceandata.CRUISE_DATA.cache_dir()
    playable = convert_recording(recording, cache, args.convert)
    minutes = recording["duration"] / 60
    print(style.good(f"replaying {recording['archive']} {recording['session']}: "
                     f"{recording['start']}, {minutes:.0f} min", sys.stderr), file=sys.stderr)
    for n in playable:
        print(f"  {n['node']} {n['session']} -> {n['platform']}"
              + (f" ({n['label']})" if n["label"] else ""), file=sys.stderr)
    return recordings.replay_sets(mission, cache, args.start_from, playable)


def cmd_replay(args: argparse.Namespace) -> int:
    probe = resolve(load_registry(), args.cruise, args.variant, "replay", args.sets, _node("replay"),
                    rerun=args.rerun)
    if args.source:
        sets = recorded_logs(args.source, probe)
        if args.start_from:
            sets += [s.split("=", 1)[0].removesuffix(".log") + f".start_from_offset={args.start_from:g}"
                     for s in sets]
    else:
        sets = recording_logs(args, probe)
    if args.rate is not None:
        sets += [s.split("=", 1)[0].removesuffix(".log") + f".rate={args.rate}"
                 for s in sets if s.split("=", 1)[0].endswith(".component.replay.log")]
    if args.check or args.test_file:
        sets += _free_ports(probe, list(args.sets) + sets)
        args.generate = args.foreground = False
    mission, layout = _generate(args, "replay", "replay", sets)
    if args.test_file:
        extra = (["--from", args.source] if args.source else []) + (["--rerun", ",".join(args.rerun)] if args.rerun else [])
        return _run_test_files(args, mission, layout, list(args.sets) + sets, "replay", extra)
    if args.generate:
        return 0
    status = launch(args, mission, layout)
    return check_replay(args, mission, layout) if args.check and status == 0 else status


def check_replay(args: argparse.Namespace, mission: Mission, layout: render.Layout) -> int:
    deadline = time.monotonic() + args.check_timeout
    playing: list[str] = []
    try:
        while time.monotonic() < deadline:
            active = (supervisor.GOOD,) + supervisor.STARTING
            playing = [s.name for s in supervisor.states(layout) or []
                       if s.name.endswith(":goby_playback") and s.state in active]
            if not playing:
                break
            time.sleep(1)
    finally:
        supervisor.stop(layout)
    if playing:
        raise MissionError(f"--check: still playing after {args.check_timeout:g} s: {', '.join(playing)}")
    toolboxes = [t.name for t in mission.registry.toolboxes]
    libraries = render.proto_libraries(layout.root, layout.prefix, toolboxes)
    lines = replaytest.check(mission, layout.run / "log", libraries)
    for line in lines:
        print(style.good(line) if line.startswith("ok ") else style.error(line, sys.stdout))
    return 0 if lines and all(line.startswith("ok ") for line in lines) else 1


def _running_layout(instance: Optional[str]) -> render.Layout:
    root = workspace.find_root()
    layouts = supervisor.find_running([t.missions for t in workspace.toolboxes(root)])
    if instance:
        layouts = [l for l in layouts if l.instance == instance]
        if not layouts:
            raise MissionError(f"{instance} is not running")
    if not layouts:
        raise MissionError("no mission is running")
    if len(layouts) > 1:
        raise MissionError("several missions are running; name one: "
                           + ", ".join(l.instance for l in layouts))
    return layouts[0]


def cmd_status(args: argparse.Namespace) -> int:
    root = workspace.find_root()
    layouts = supervisor.find_running([t.missions for t in workspace.toolboxes(root)])
    if args.instance:
        layouts = [l for l in layouts if l.instance == args.instance]
    if not layouts:
        print(style.attention(f"{args.instance} is not running" if args.instance
                              else "no mission is running"))
        return 3
    status = 0
    for layout in layouts:
        url = supervisor.http_url(layout)
        print(style.heading(layout.instance) + style.note(f" ({layout.run})")
              + (f" {style.command(url)}" if url else "") + ":")
        for s in supervisor.states(layout) or []:
            state = f"{s.state:<9}"
            state = style.good(state) if s.state == supervisor.GOOD else style.attention(state) \
                if s.state in ("STARTING", "STOPPING", "STOPPED") else style.error(state, sys.stdout)
            print(f"  {s.name:<40} {state} {s.description}")
            status = status if s.state == supervisor.GOOD else 3
    return status


def cmd_stop(args: argparse.Namespace) -> int:
    layout = _running_layout(args.instance)
    supervisor.stop(layout)
    print(style.good(f"stopped {layout.instance}"))
    return 0


def cmd_tail(args: argparse.Namespace) -> int:
    layout = _running_layout(args.instance)
    if not args.program:
        log = layout.run / "log" / "supervisord.log"
        cmd = ["tail", "-n", "40"] + (["-f"] if args.follow else []) + [str(log)]
        return subprocess.call(cmd)
    names = [s.name for s in supervisor.states(layout) or []]
    matches = [n for n in names if n == args.program or n.endswith(":" + args.program)
               or n.replace("_", "/", 1).startswith(args.program.replace(":", "/"))]
    if args.program in names:
        matches = [args.program]
    if len(matches) != 1:
        raise MissionError(f"'{args.program}' matches {', '.join(matches) or 'nothing'}; programs: "
                           + ", ".join(names))
    return supervisor.supervisorctl(layout, "tail", *(["-f"] if args.follow else []), matches[0],
                                    capture=False).returncode


def _free_ports(probe: Mission, sets: Sequence[str]) -> list[str]:
    """`--set` entries that move every port range not set in `sets` to free ports, so tests never
    meet other missions on this machine."""
    given = {s.split("=", 1)[0].strip().removeprefix("cruise.") for s in sets}
    out = []
    for port_range, count in missiontest.ports_needed(probe).items():
        key = "port_base" if port_range is None else f"port_ranges.{port_range}"
        if key not in given:
            out.append(f"{key}={missiontest.free_port_base(count)}")
    return out


def cmd_test(args: argparse.Namespace) -> int:
    sets = list(args.sets)
    probe = resolve(load_registry(), args.cruise, args.variant, "sim", sets, _node("sim"))
    sets += _free_ports(probe, sets)
    args.generate = False
    mission, layout = _generate(args, "sim", "test", sets[len(args.sets):])
    return _run_test_files(args, mission, layout, sets, "sim")


def _run_test_files(args: argparse.Namespace, mission: Mission, layout: render.Layout, sets: Sequence[str],
                    mode: str, extra: Sequence[str] = ()) -> int:
    selection = render.select(mission, args.platform, args.subsystem)
    mode_args = [args.cruise] + ([args.variant] if args.variant else []) + list(extra)
    for s in sets:
        mode_args += ["--set", s]
    for p in args.platform:
        mode_args += ["--platform", p]
    for s in args.subsystem:
        mode_args += ["--subsystem", s]
    files = [Path(f).resolve() for f in args.test_file] or missiontest.test_files(mission)
    for f in files:
        if not f.is_file():
            raise MissionError(f"no test file {f}")
    return missiontest.run(mission, layout, selection, files, mode_args, args.wait, args.goby,
                           args.goby_args, mode)


def cmd_visualize(args: argparse.Namespace) -> int:
    mission = _resolve(args, args.mode)
    baseline = None
    if mission.variant:
        try:
            baseline = resolve(mission.registry, args.cruise, None, args.mode, args.sets, _node(args.mode))
        except MissionError:
            pass
    text = graph.to_dot(mission, args.platform, args.subsystem, args.depth, args.params, args.explain,
                        baseline)
    if args.output == "-":
        print(text, end="")
        return 0
    output = Path(args.output or f"{render.instance_name(mission.name, mission.variant)}.svg")
    written, rendered = graph.write(text, output)
    print(style.good(f"wrote {', '.join(str(p) for p in written)}", sys.stderr), file=sys.stderr)
    if not rendered:
        print(style.attention(f"Graphviz's dot is not installed, so {output} was not drawn; install it "
                              f"(`{graph.INSTALL}`) or run `dot -T{graph.output_format(output)} "
                              f"-o {output} {written[0]}` elsewhere", sys.stderr), file=sys.stderr)
    return 0


def _selection_arguments(parser: argparse.ArgumentParser) -> None:
    parser.add_argument("--platform", action="append", default=[], metavar="P",
                        help="only this platform (repeatable)")
    parser.add_argument("--subsystem", action="append", default=[], metavar="S",
                        help="only this subsystem (repeatable)")
    parser.add_argument("--instance", metavar="NAME",
                        help="name of the output and run directories (default: <cruise>[_<variant>])")


def _launch_arguments(parser: argparse.ArgumentParser) -> None:
    parser.add_argument("--generate", action="store_true", help="only generate, do not start")
    parser.add_argument("--execute", action="store_true",
                        help="start what was generated before, without generating")
    parser.add_argument("--foreground", action="store_true",
                        help="run supervisord in the foreground until interrupted")
    parser.add_argument("--wait", type=float, default=60, metavar="SECONDS",
                        help="how long processes may take to reach RUNNING (default 60)")


def parser() -> argparse.ArgumentParser:
    p = style.ArgumentParser(prog="lamss mission",
                                description="Generate, run and test lamss3 missions.")
    sub = p.add_subparsers(dest="command", metavar="<command>", title="Commands")

    s = sub.add_parser("list", help="list the cruises and their variants, or one cruise's platforms")
    s.add_argument("cruise", nargs="?")
    s.add_argument("variant", nargs="?", help="with a cruise: list the platforms with this variant")
    s.add_argument("--mode", choices=MODES, default="sim",
                   help="with a cruise: list the components of this mode (default: sim)")
    s.set_defaults(func=cmd_list)

    s = sub.add_parser("show", help="print the resolved mission, or where parameters come from")
    _mission_arguments(s)
    s.add_argument("--mode", choices=MODES, default="sim")
    s.add_argument("--explain", metavar="KEY", action="append", default=[],
                   help="print where KEY's value comes from: every layer of a parameter, or why a "
                        "concept is there; a pattern (platform.*.speed) prints one line per match "
                        "(repeatable)")
    s.add_argument("--explain-all", action="store_true",
                   help="one line for every value in the mission and where it comes from")
    s.set_defaults(func=cmd_show)

    s = sub.add_parser("generate", help="write the configuration without starting anything")
    _mission_arguments(s)
    s.add_argument("--mode", choices=MODES, default="sim")
    _selection_arguments(s)
    s.add_argument("--explain", metavar="KEY", action="append", default=[],
                   help="print where KEY's value comes from instead of generating (repeatable)")
    s.set_defaults(func=cmd_generate)

    s = sub.add_parser("sim", help="generate and start a simulation of the whole fleet on this machine")
    _mission_arguments(s)
    _selection_arguments(s)
    _launch_arguments(s)
    s.set_defaults(func=cmd_sim)

    s = sub.add_parser("run", help="generate and start one platform's subsystems on this machine")
    _mission_arguments(s)
    _selection_arguments(s)
    _launch_arguments(s)
    s.set_defaults(func=cmd_run)

    s = sub.add_parser("replay", help="generate and start the fleet on what it recorded, played "
                                      "back as if recorded now: a variant's recorded session, or "
                                      "the logs of another instance")
    _mission_arguments(s)
    s.add_argument("--from", dest="source", metavar="INSTANCE",
                   help="the instance whose logs to play: its name, run directory or log directory "
                        "(default: the variant's recording)")
    s.add_argument("--rate", type=float, metavar="R", help="playback rate (default 1)")
    s.add_argument("--rerun", type=_names, default=[], metavar="APPS",
                   help="components to run again on the recording, comma-separated (e.g. "
                        "tracker,optimizer); their recorded output moves to "
                        "lamss::replay::reference::<group>")
    s.add_argument("--start-from", type=float, default=0, metavar="SECONDS",
                   help="start this many seconds into the recording")
    s.add_argument("--convert", action="store_true",
                   help="convert the recording's logs again, even where they already are")
    s.add_argument("--check", action="store_true",
                   help="on free ports, wait for the recordings to end, stop, and check that each "
                        "subsystem logged every recorded message again; for tests")
    s.add_argument("--check-timeout", type=float, default=600, metavar="SECONDS",
                   help="how long the recordings may take to play with --check (default 600)")
    s.add_argument("--test-file", action="append", default=[], metavar="FILE",
                   help="on free ports, run this goby test file against the replay (repeatable); "
                        "arguments after -- go to `goby test run`")
    s.add_argument("--goby", default="goby", help="the goby tool for --test-file (default: goby on PATH)")
    _selection_arguments(s)
    _launch_arguments(s)
    s.set_defaults(func=cmd_replay, goby_args=[])

    s = sub.add_parser("test", help="run the cruise's goby test files against it; "
                                    "arguments after -- go to `goby test run`",
                       usage="%(prog)s [options] cruise [variant] [-- goby test run options]")
    _mission_arguments(s)
    _selection_arguments(s)
    s.add_argument("--test-file", action="append", default=[], metavar="FILE",
                   help="run this test file (repeatable; default: the cruise's test/ directory)")
    s.add_argument("--wait", type=float, default=60, metavar="SECONDS",
                   help="how long processes may take to reach RUNNING (default 60)")
    s.add_argument("--goby", default="goby", help="the goby tool (default: goby on PATH)")
    s.set_defaults(func=cmd_test, goby_args=[])

    s = sub.add_parser("visualize", help="draw the resolved mission as a Graphviz graph")
    _mission_arguments(s)
    s.add_argument("--mode", choices=MODES, default="sim")
    s.add_argument("--platform", action="append", default=[], metavar="P",
                   help="only this platform (repeatable)")
    s.add_argument("--subsystem", action="append", default=[], metavar="S",
                   help="only subsystems of this name (repeatable)")
    s.add_argument("-o", "--output", metavar="FILE",
                   help="the image to write, its format from the extension: svg, png, pdf or dot; "
                        "- prints the DOT (default: <cruise>[_<variant>].svg, beside its .dot)")
    s.add_argument("--depth", choices=graph.DEPTHS, default="process",
                   help="how far down to draw (default: process)")
    s.add_argument("--params", choices=graph.PARAMS, default="key",
                   help="which parameters to label nodes with: key (the cruise's datum and warp, the "
                        "platforms' type and modem_id, subsystem ports, and any value set outside the "
                        "concept's own classes), all or none (default: key)")
    s.add_argument("--explain", action="store_true",
                   help="add each concept's class file and where it is listed to its SVG tooltip")
    s.set_defaults(func=cmd_visualize)

    s = sub.add_parser("status", help="show the state of every process of the running missions")
    s.add_argument("instance", nargs="?")
    s.set_defaults(func=cmd_status)

    s = sub.add_parser("stop", help="stop a running mission and all its processes")
    s.add_argument("instance", nargs="?", help="needed when more than one is running")
    s.set_defaults(func=cmd_stop)

    s = sub.add_parser("tail", help="print a process's output (or supervisord's log)")
    s.add_argument("program", nargs="?", help="e.g. gobyd or topside_main:gobyd")
    s.add_argument("-f", "--follow", action="store_true")
    s.add_argument("--instance", metavar="NAME", help="needed when more than one is running")
    s.set_defaults(func=cmd_tail)
    return p


def _pycache_in_build() -> None:
    """Compile the missions trees' modules into build/pycache, not beside them, unless
    PYTHONPYCACHEPREFIX already chose a place."""
    if sys.pycache_prefix is None:
        try:
            sys.pycache_prefix = str(workspace.find_root() / "build" / "pycache")
        except MissionError:
            pass


def main(argv: Optional[Sequence[str]] = None) -> int:
    p = parser()
    argv = list(sys.argv[1:] if argv is None else argv)
    passed: list[str] = []
    if argv and argv[0] in ("test", "replay") and "--" in argv:
        i = argv.index("--")
        argv, passed = argv[:i], argv[i + 1:]
    args = p.parse_args(argv)
    if passed:
        args.goby_args = passed
    if not getattr(args, "func", None):
        p.print_help()
        return 0
    _pycache_in_build()
    try:
        return args.func(args)
    except MissionError as e:
        style.print_error("lamss mission", e)
        return 1
