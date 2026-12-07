# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The real core (and gui) missions trees: the example cruise resolves and renders, with and
without the viewer, and the MOOS half of the interprocess component can be turned off."""

import os
import sys
from pathlib import Path
from types import SimpleNamespace

import pytest

from lamss.mission import MissionError, Registry, Toolbox, cli, render, resolve

ROOT = Path(__file__).resolve().parents[4]


def registry(*toolboxes):
    return Registry([Toolbox(t, ROOT / t / "missions") for t in ("core",) + toolboxes]).load()


def processes(mission, platform="topside", subsystem="main"):
    s = next(s for s in mission.platform(platform).resolved_subsystems if s.name == subsystem)
    return [p.name for c in s.components for p in c.active_processes()]


def write(mission, tmp_path):
    layout = render.Layout(ROOT, tmp_path / "usr", tmp_path / "missions", "example")
    render.generate(mission, layout)
    return {p.relative_to(layout.build): p.read_text()
            for p in sorted(layout.build.rglob("*")) if p.is_file()}


def test_example_without_gui():
    m = resolve(registry(), "example")
    assert processes(m) == ["gobyd", "MOOSDB", "goby_moos_gateway", "goby_coroner", "goby_logger",
                            "pLogger", "pViewMessage"]
    assert any("'viewer' left out" in n for n in m.notes)
    health = m.to_dict()["platform"]["topside"]["subsystem"]["main"]["component"]["health"]
    assert health["expected"] == ["gobyd", "goby_moos_gateway", "goby_coroner", "goby_logger"]


def test_example_with_gui(monkeypatch):
    monkeypatch.delenv("DISPLAY", raising=False)
    monkeypatch.delenv("WAYLAND_DISPLAY", raising=False)
    m = resolve(registry("gui"), "example")
    assert processes(m)[-1] == "goby_liaison"
    assert not m.notes
    # liaison's web page comes from the http range, clear of the MOOS ports from port_base
    ports = m.platform("topside").resolved_subsystems[0].allocated_ports
    assert ports["liaison"] == 50000 and ports["moosdb"] == 9000


def test_moos_off_needs_no_moos_apps():
    # resolving alone reports it, so `lamss mission list` and `show` do too
    with pytest.raises(MissionError, match="view_message is a MOOS app"):
        resolve(registry(), "example",
                sets=["platform.topside.subsystem.main.component.interprocess.moos=false"])


def test_render_is_reproducible_and_complete(tmp_path):
    first = write(resolve(registry("gui"), "example"), tmp_path / "a")
    second = write(resolve(registry("gui"), "example"), tmp_path / "a")
    assert first == second
    main = Path("topside/main")
    assert {p.name for p in first if p.parent == main} == {
        "context.yaml", "env.sh", "supervisord.conf", "gobyd.pb.cfg", "goby_moos_gateway.pb.cfg",
        "goby_coroner.pb.cfg", "goby_logger.pb.cfg", "last.moos", "goby_liaison.pb.cfg"}
    assert "ProcessConfig = pViewMessage" in first[main / "last.moos"]
    assert 'expected_name: "goby_moos_gateway"' in first[main / "goby_coroner.pb.cfg"]


def test_warp_switches_goby_apps_to_sim_time(tmp_path):
    out = write(resolve(registry(), "example", sets=["warp=10"]), tmp_path)
    assert "warp_factor: 10" in out[Path("topside/main/gobyd.pb.cfg")]
    assert "MOOSTimeWarp = 10" in out[Path("topside/main/last.moos")]


def test_moos_off_allocates_no_moosdb_port():
    registry()
    from missions.component.interprocess import Interprocess

    interprocess = Interprocess()
    interprocess.params = {"moos": True, "verbosity": "WARN"}
    assert interprocess.active_ports() == ["moosdb"]
    interprocess.params = {"moos": False, "verbosity": "WARN"}
    assert interprocess.active_ports() == []


def test_plogger_runs_only_with_moos():
    registry()
    from missions.component.interprocess import Interprocess
    from missions.component.logging import Logging

    interprocess = Interprocess()
    logging = Logging()
    logging.subsystem = SimpleNamespace(components=[interprocess, logging])
    interprocess.params = {"moos": True, "verbosity": "WARN"}
    assert logging.active_plugs() == ["goby_logger.pb.cfg.j2", "pLogger.moos.j2"]
    interprocess.params = {"moos": False, "verbosity": "WARN"}
    assert logging.active_plugs() == ["goby_logger.pb.cfg.j2"]


def test_moos_off_runs_only_gobyd():
    registry()
    from missions.component.interprocess import Interprocess

    interprocess = Interprocess()
    interprocess.params = {"moos": True, "verbosity": "WARN"}
    on = {p.name: p for p in interprocess.active_processes()}
    assert list(on) == ["gobyd", "MOOSDB", "goby_moos_gateway"]
    assert on["goby_moos_gateway"].command.startswith("lamss_goby_moos_gateway ")
    assert on["gobyd"].health and not on["MOOSDB"].health
    interprocess.params = {"moos": False, "verbosity": "WARN"}
    assert [p.name for p in interprocess.active_processes()] == ["gobyd"]


def test_every_value_of_the_example_explains():
    for toolboxes in ((), ("gui",)):
        mission = resolve(registry(*toolboxes), "example")
        explained = {key: mission.explain(key)[1][-1] for key in mission.keys()}
        assert [k for k, e in explained.items() if e.location is None] == ["mode", "variant"]
        assert explained["platform.topside.subsystem.main.ports.moosdb"].source == "cruise.port_base"
        assert explained["platform.topside.subsystem.main.component.interprocess.community"].kind == "derived"


def test_viewer_links_to_the_map_with_age_and_depth_on(tmp_path):
    mission = resolve(registry("gui"), "example")
    topside = next(s for s in mission.platform("topside").resolved_subsystems if s.name == "main")
    viewer = next(c for c in topside.components if c.name == "viewer")
    port = topside.allocated_ports["liaison"]
    assert viewer.links() == {"map": f"http://localhost:{port}/map"}
    out = write(mission, tmp_path)
    liaison = out[Path("topside/main/goby_liaison.pb.cfg")]
    assert "show_age: true" in liaison and "show_depth: true" in liaison


def test_marine_viewer_auto_is_for_topsides_only(monkeypatch):
    monkeypatch.setenv("DISPLAY", ":0")
    monkeypatch.setattr("shutil.which", lambda name: "/usr/bin/" + name)
    mission = resolve(registry("gui"), "example")
    viewer = next(c for s in mission.platform("topside").resolved_subsystems for c in s.components
                  if c.name == "viewer")
    assert viewer.marine_viewer()
    viewer.platform.params["type"] = "auv"
    assert not viewer.marine_viewer()


def recorded(tmp_path, platform="topside", subsystem="main"):
    """A run directory as `lamss mission sim` leaves it, with two goby_logger files of which the
    newer is played."""
    log_dir = tmp_path / "run" / "log" / platform / subsystem
    log_dir.mkdir(parents=True)
    for name, mtime in (("topside_20990101T000000.goby", 1), ("topside_20990101T010000.goby", 2)):
        (log_dir / name).write_bytes(b"")
        os.utime(log_dir / name, (mtime, mtime))
    return tmp_path / "run"


def test_replay_plays_what_each_subsystem_recorded(tmp_path):
    reg = registry("gui")
    probe = resolve(reg, "example", mode="replay")
    sets = cli.recorded_logs(str(recorded(tmp_path)), probe)
    assert sets == [f"platform.topside.subsystem.main.component.replay.log="
                    f"{tmp_path}/run/log/topside/main/topside_20990101T010000.goby"]
    m = resolve(reg, "example", mode="replay", sets=sets)
    assert processes(m) == ["gobyd", "MOOSDB", "goby_moos_gateway", "goby_coroner", "goby_logger",
                            "pLogger", "pViewMessage", "goby_liaison", "goby_playback"]
    config = write(m, tmp_path)[Path("topside/main/goby_playback.pb.cfg")]
    assert 'input_file: "' + sets[0].split("=", 1)[1] + '"' in config
    from missions.component.replay import replay
    assert ("shift_time: true" in config) == replay.playback_shifts_time(replay.shutil.which("goby_playback"))


def test_a_playing_replay_adds_its_gateway_plugin_when_installed(tmp_path):
    log = recorded(tmp_path) / "log/topside/main/topside_20990101T010000.goby"
    key = "platform.topside.subsystem.main.component.replay"
    env = "topside/main/env.sh"
    assert "LAMSS_GATEWAY_PLUGINS" not in write(resolve(registry(), "example", mode="replay",
                                                        sets=[f"{key}.log={log}"]), tmp_path / "a")[Path(env)]
    lib = tmp_path / "b" / "usr" / "lib" / "liblamss_replay_moos_gateway_plugin.so"
    lib.parent.mkdir(parents=True)
    lib.write_bytes(b"")
    out = write(resolve(registry(), "example", mode="replay", sets=[f"{key}.log={log}"]), tmp_path / "b")
    assert "export LAMSS_GATEWAY_PLUGINS=liblamss_replay_moos_gateway_plugin.so" in out[Path(env)]
    out = write(resolve(registry(), "example", mode="replay", sets=[f"{key}.log={log}", f"{key}.gateway_plugin=false"]),
                tmp_path / "b")
    assert "LAMSS_GATEWAY_PLUGINS" not in out[Path(env)]


def test_replay_shifts_the_times_lamss3_gives_no_cf_name(tmp_path, monkeypatch):
    """goby_playback shifts a time only when its .proto says it is one; the Replay names the rest."""
    log = recorded(tmp_path) / "log/topside/main/topside_20990101T010000.goby"
    from missions.component.replay import replay
    monkeypatch.setattr(replay, "playback_shifts_time", lambda path: True)
    m = resolve(registry(), "example", mode="replay",
                sets=[f"platform.topside.subsystem.main.component.replay.log={log}"])
    config = write(m, tmp_path)[Path("topside/main/goby_playback.pb.cfg")]
    for type, field in (("lamss.core.LegacyNodeReport", "utc_time"), ("lamss.core.LAMSS_STATUS", "timestamp")):
        assert (f'cf_variable {{ type: "{type}" field: "{field}" udunits: "s" '
                f'cf {{ standard_name: "time" }} }}') in config


def test_replay_without_a_log_plays_nothing():
    assert "goby_playback" not in processes(resolve(registry(), "example", mode="replay"))


def test_replay_needs_a_recording(tmp_path):
    with pytest.raises(MissionError, match="no goby_logger file"):
        cli.recorded_logs(str(recorded(tmp_path, "macrura")), resolve(registry(), "example", mode="replay"))
    with pytest.raises(MissionError, match="no such instance or directory"):
        cli.recorded_logs(str(tmp_path / "nothing"), resolve(registry(), "example", mode="replay"))


def test_replay_time_shift_and_group_map_need_the_extended_goby_playback(tmp_path):
    log = recorded(tmp_path) / "log/topside/main/topside_20990101T010000.goby"
    key = "platform.topside.subsystem.main.component.replay"
    from missions.component.replay import replay
    replay._playback_shifts_time.cache_clear()
    if replay.playback_shifts_time(replay.shutil.which("goby_playback")):
        pytest.skip("this goby_playback has shift_time")
    with pytest.raises(MissionError, match="need a goby_playback with them"):
        resolve(registry(), "example", mode="replay", sets=[f"{key}.log={log}", f"{key}.shift_time=true"])


def test_replay_check_compares_each_played_group_in_order():
    """The middleware's own traffic and withheld groups are left out; a message replayed twice,
    or with its recorded times when they were to be shifted, is reported."""
    from lamss.mission.replaytest import Entry, compare
    fix = lambda t: Entry("nav", "NodeStatus", f"time: {t} x: 1")
    recorded = [Entry("goby::health::response", "H", "a"), fix(1796600157.26),
                Entry("lamss::moos::NODE_REPORT::out", "R", "b"), fix(1796600158.26)]
    assert compare(recorded, [fix(1796600157.26), fix(1796600158.26)], False, "(?!.*::out$).*") == (2, [])
    assert compare(recorded, [fix(1796700000.5), fix(1796700001.5)], True, "(?!.*::out$).*") == (2, [])
    count, problems = compare(recorded, [fix(1796600157.26)] * 3, False, "(?!.*::out$).*")
    assert problems == ["nav: 2 recorded, 3 replayed, first difference at message 2"]
    _, problems = compare(recorded, [fix(1796600157.26), fix(1796600158.26)], True, "(?!.*::out$).*")
    assert problems == ["nav: replayed with the recorded times"]


def test_viewer_loads_liaison_plugins(tmp_path):
    key = "platform.topside.subsystem.main.component.viewer.liaison_plugins"
    out = write(resolve(registry("gui"), "example", sets=[(key, ["liba.so", "libb.so"])]), tmp_path / "a")
    assert 'GOBY_LIAISON_PLUGINS="liba.so:libb.so"' in out[Path("topside/main/supervisord.conf")]
    assert "export GOBY_LIAISON_PLUGINS=liba.so:libb.so" in out[Path("topside/main/env.sh")]
    out = write(resolve(registry("gui"), "example"), tmp_path / "b")
    assert "GOBY_LIAISON_PLUGINS" not in out[Path("topside/main/supervisord.conf")]


def test_replay_moves_the_recorded_outputs_of_what_runs_again(tmp_path, monkeypatch):
    """A component that runs on the replay and names its recorded outputs gets them moved to
    lamss::replay::reference::<group>; lamss3's times without a CF name are shifted."""
    log = recorded(tmp_path) / "log/topside/main/topside_20990101T010000.goby"
    m = resolve(registry(), "example", mode="replay",
                sets=[f"platform.topside.subsystem.main.component.replay.log={log}"])
    components = m.platform("topside").resolved_subsystems[0].components
    replay = next(c for c in components if c.name == "replay")
    monkeypatch.setattr(sys.modules[type(replay).__module__], "playback_shifts_time", lambda path: True)
    health = next(c for c in components if c.name == "health")
    monkeypatch.setattr(type(health), "replay_outputs", ["goby::health::report", "a.b"])
    config = write(m, tmp_path)[Path("topside/main/goby_playback.pb.cfg")]
    assert ('group_map { regex: "^goby::health::report$" format: "lamss::replay::reference::$&" }'
            in config)
    assert r'group_map { regex: "^a\\.b$"' in config
    assert ('cf_variable { type: "lamss.core.LegacyNodeReport" field: "utc_time" udunits: "s" '
            'cf { standard_name: "time" } }') in config


def test_replay_check_follows_the_group_map_and_tolerates_rerun_output():
    from lamss.mission.replaytest import Entry, compare, mapped
    group_map = {r"^lamss::goby::pAcommsHandler_multiplex$": "lamss::replay::reference::$&",
                 r"^icex_(.*)$": "ref::$1"}
    assert mapped("lamss::goby::pAcommsHandler_multiplex", group_map) == \
        "lamss::replay::reference::lamss::goby::pAcommsHandler_multiplex"
    assert mapped("icex_tracker_mm_tx", group_map) == "ref::tracker_mm_tx"
    assert mapped("nav", group_map) == "nav"
    out = lambda n: Entry("lamss::goby::pAcommsHandler_multiplex", "R", f"n: {n}")
    ref = lambda n: Entry("lamss::replay::reference::lamss::goby::pAcommsHandler_multiplex", "R", f"n: {n}")
    nav = lambda n: Entry("nav", "N", f"n: {n}")
    recorded = [out(1), nav(1), out(2), nav(2)]
    # the re-run's own results on the live group, and its node reports among the recorded
    replayed = [nav(1), ref(1), out(9), nav(7), ref(2), nav(2)]
    assert compare(recorded, replayed, False, group_map=group_map, others=True) == (4, [])
    _, problems = compare(recorded, replayed, False, group_map=group_map)
    assert problems == ["nav: 2 recorded, 3 replayed, first difference at message 2"]
    _, problems = compare(recorded, [nav(2), ref(1), ref(2)], False, group_map=group_map, others=True)
    assert problems == ["nav: 2 recorded, 1 replayed, message 1 not replayed in order"]
