# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""A cruise variant's `Recording`: the session's parameters in the cruise, which recorded node plays
into which platform and from when, the checks made while resolving, and how `lamss mission replay`
finds (or has converted) the converted logs. No recorded data is needed."""

import subprocess
from pathlib import Path
from types import SimpleNamespace

import pytest

from lamss.mission import MissionError, RecordedNode, Recording, cli, resolve
from lamss.mission import recording as recordings
from lamss.mission.replaytest import Entry, played_from

REPLAY = {
    "core/missions/component/replay/replay.py": """
        class Replay(Component):
            in_replay = True
            params = {"log": None, "start_from_offset": 0}
        """,
    "core/missions/platform/topside/topside.py": """
        from missions.component.interprocess import Interprocess
        from missions.component.logging import Logging
        from missions.component.replay import Replay
        class Topside(Platform):
            params = {"type": "topside"}
            components = [Interprocess, Logging(level="WARN"), optional("viewer")]
            replay_components = [Replay]
        """,
    "extra/missions/platform/auv/glider/glider.py": """
        from missions.platform.auv import Auv
        from missions.component.health import Health
        from missions.component.replay import Replay
        class Glider(Auv):
            params = {"max_depth": 200, "speed": 0.3}
            components = Auv.components + [Health]
            replay_components = [Replay]
        """,
    "extra/missions/cruise/trial/trial_dive.py": """
        from missions.cruise.trial import Trial
        @variant("dive")
        class TrialDive(Trial):
            recording = Recording("2030-01-trial", "20300101T120000", "2030-01-01T12:00:05+00:00", 600,
                                  datum={"lat": 42.6, "lon": -70.4}, op_box=[[0, 0], [10, 0], [10, 10]],
                                  params={"warp": 2},
                                  nodes=[RecordedNode("topside", "20300101T120000", "2030-01-01T12:00:05+00:00"),
                                         RecordedNode("glider-stand-in", "20300101T115900",
                                                      "2030-01-01T11:59:00+00:00", platform="glider",
                                                      label="a buoy as glider")])
        """,
    "extra/missions/cruise/trial/trial_dive_moved.py": """
        from missions.cruise.trial.trial_dive import TrialDive
        @variant("dive_moved")
        class TrialDiveMoved(TrialDive):
            params = {"datum": {"lat": 43.0}}
        """,
}


def dive(tree, mode="sim", variant="dive", **kwargs):
    return resolve(tree(REPLAY), "trial", variant, mode, **kwargs)


def test_the_session_sets_the_cruise_parameters_in_every_mode(tree):
    for mode in ("sim", "replay"):
        cruise = dive(tree, mode).to_dict()["cruise"]
        assert cruise["datum"] == {"lat": 42.6, "lon": -70.4}
        assert cruise["op_box"] == [[0, 0], [10, 0], [10, 10]]
        assert cruise["warp"] == 2
        recording = cruise["recording"]
        assert (recording["archive"], recording["session"], recording["duration"]) == (
            "2030-01-trial", "20300101T120000", 600)
        assert [(n["node"], n["platform"], n["offset"], n["label"]) for n in recording["nodes"]] == [
            ("topside", "topside", 0, None), ("glider-stand-in", "glider", -65, "a buoy as glider")]
    assert "recording" not in resolve(tree(REPLAY), "trial").to_dict()["cruise"]


def test_the_recording_is_a_variant_layer_below_the_class_params(tree):
    m = dive(tree, variant="dive_moved")
    assert m.to_dict()["cruise"]["datum"] == {"lat": 43.0, "lon": -70.4}
    value, layers = m.explain("datum.lon")
    assert value == -70.4
    assert [(e.kind, e.source) for e in layers if e.wins] == [("variant", "TrialDive.recording")]
    assert m.location_text(layers[-1].location).endswith("trial_dive.py:7")


def test_replay_sets_play_each_log_aligned_to_the_session(tree, tmp_path):
    m = dive(tree, "replay")
    sets = recordings.replay_sets(m, tmp_path)
    converted = tmp_path / "2030-01-trial" / "converted"
    assert sets == [f"platform.topside.subsystem.main.component.replay.log={converted}/20300101T120000/topside.goby",
                    "platform.topside.subsystem.main.component.replay.start_from_offset=0",
                    f"platform.glider.subsystem.main.component.replay.log="
                    f"{converted}/20300101T115900/glider-stand-in.goby",
                    # the glider's log started 65 s before the session
                    "platform.glider.subsystem.main.component.replay.start_from_offset=65"]
    assert recordings.replay_sets(m, tmp_path, 100)[-1].endswith("start_from_offset=165")


def test_a_recorded_node_must_play_into_the_fleet(tree):
    files = dict(REPLAY)
    files["extra/missions/cruise/trial/trial_dive.py"] = files["extra/missions/cruise/trial/trial_dive.py"].replace(
        'platform="glider"', 'platform="kayak"')
    with pytest.raises(MissionError, match="no platform 'kayak' in cruise trial"):
        resolve(tree(files), "trial", "dive")


def test_in_replay_its_subsystem_needs_a_replay_component(tree):
    files = dict(REPLAY)
    files["extra/missions/platform/auv/glider/glider.py"] = files[
        "extra/missions/platform/auv/glider/glider.py"].replace("replay_components = [Replay]", "")
    resolve(tree(files), "trial", "dive")
    with pytest.raises(MissionError, match="platform.glider.subsystem.main has no replay component"):
        resolve(tree(files), "trial", "dive", "replay")


@pytest.mark.parametrize("change, error", [
    (dict(start="noon"), "not an ISO 8601 time"),
    (dict(start="2030-01-01T12:00:00"), "needs a time zone"),
    (dict(duration=0), "duration must be positive"),
    (dict(nodes=[]), "no nodes"),
    (dict(params={"datum": {}}), "set datum and op_box as fields"),
    (dict(nodes=[RecordedNode("a", "s", "2030-01-01T12:00:00Z", platform="p"),
                 RecordedNode("b", "s", "2030-01-01T12:00:00Z", platform="p")]), "two logs play into platform p"),
])
def test_recording_checks(change, error):
    args = dict(archive="a", session="s", start="2030-01-01T12:00:00Z", duration=1,
                nodes=[RecordedNode("n", "s", "2030-01-01T12:00:00Z")])
    args.update(change)
    with pytest.raises(MissionError, match=error):
        Recording(**args)


def test_replay_converts_only_what_is_missing(tree, tmp_path, monkeypatch):
    recording = dive(tree, "replay").to_dict()["cruise"]["recording"]
    calls = []

    def run(command, **kwargs):
        calls.append(command[4:])
        if "--help" not in command:
            node = next(n for n in recording["nodes"] if n["node"] == command[command.index("--node") + 1])
            path = recordings.converted_log(tmp_path, recording["archive"], node)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"")
        return subprocess.CompletedProcess(command, 0)

    monkeypatch.setattr(cli.subprocess, "run", run)
    topside = recording["nodes"][0]
    recordings.converted_log(tmp_path, recording["archive"], topside).parent.mkdir(parents=True)
    recordings.converted_log(tmp_path, recording["archive"], topside).write_bytes(b"")
    assert cli.convert_recording(recording, tmp_path, force=False) == recording["nodes"]
    assert calls == [["--help"], ["2030-01-trial", "20300101T115900", "--node", "glider-stand-in"]]
    calls.clear()
    cli.convert_recording(recording, tmp_path, force=False)
    assert calls == []
    cli.convert_recording(recording, tmp_path, force=True)
    assert calls[1:] == [["2030-01-trial", "20300101T120000", "--node", "topside", "--force"],
                         ["2030-01-trial", "20300101T115900", "--node", "glider-stand-in", "--force"]]


def test_replay_without_lamss_data_convert_says_so(tree, tmp_path, monkeypatch):
    recording = dive(tree, "replay").to_dict()["cruise"]["recording"]
    monkeypatch.setattr(cli.subprocess, "run", lambda command, **kwargs: subprocess.CompletedProcess(command, 2))
    with pytest.raises(MissionError, match=r"no `lamss data convert`.*glider-stand-in.goby\); --from plays"):
        cli.convert_recording(recording, tmp_path, force=False)


def test_replay_needs_from_or_a_recording(tree, monkeypatch):
    args = SimpleNamespace(convert=False, start_from=0)
    with pytest.raises(MissionError, match=r"--from INSTANCE or a variant of trial with a recording "
                                           r"\(dive, dive_moved\)"):
        cli.recording_logs(args, resolve(tree(REPLAY), "trial", mode="replay"))


def test_a_check_compares_only_what_a_start_offset_plays():
    entries = [Entry("g", "T", str(i), 1000.0 + i) for i in range(5)]
    assert played_from(entries, 0) == entries
    assert played_from(entries, -10) == entries
    assert [e.text for e in played_from(entries, 2.5)] == ["3", "4"]
    assert played_from([Entry("g", "T", "x")], 5) == [Entry("g", "T", "x")]


def test_a_node_that_does_not_convert_is_left_out(tree, tmp_path, monkeypatch, capsys):
    m = dive(tree, "replay")
    recording = m.to_dict()["cruise"]["recording"]
    topside, glider = recording["nodes"]

    def run(command, **kwargs):
        if "topside" in command:
            path = recordings.converted_log(tmp_path, recording["archive"], topside)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"")
            return subprocess.CompletedProcess(command, 0)
        return subprocess.CompletedProcess(command, 0 if "--help" in command else 1)

    monkeypatch.setattr(cli.subprocess, "run", run)
    assert cli.convert_recording(recording, tmp_path, force=False) == [topside]
    assert "glider-stand-in 20300101T115900 did not convert" in capsys.readouterr().err
    sets = recordings.replay_sets(m, tmp_path, nodes=[topside])
    assert [s.split("=")[0] for s in sets] == ["platform.topside.subsystem.main.component.replay.log",
                                              "platform.topside.subsystem.main.component.replay.start_from_offset"]
    monkeypatch.setattr(cli.subprocess, "run", lambda command, **kwargs: subprocess.CompletedProcess(
        command, 0 if "--help" in command else 1))
    with pytest.raises(MissionError, match="none of the logs of 2030-01-trial 20300101T120000"):
        cli.convert_recording(recording, tmp_path / "empty", force=False)


@pytest.mark.parametrize("source, extra", [(None, ["--rerun", "tracker,optimizer"]),
                                           ("old", ["--from", "old", "--rerun", "tracker,optimizer"])])
def test_a_test_file_replays_the_session_or_the_instance(monkeypatch, source, extra):
    """The goby test's fixture repeats the replay's own source: a recorded session has no --from."""
    sets = ["platform.p.subsystem.main.component.replay.log=x.goby"]
    run = {}
    monkeypatch.setattr(cli, "load_registry", lambda: None)
    monkeypatch.setattr(cli, "resolve", lambda *a, **k: "probe")
    monkeypatch.setattr(cli, "recorded_logs", lambda source, probe: list(sets))
    monkeypatch.setattr(cli, "recording_logs", lambda args, probe: list(sets))
    monkeypatch.setattr(cli, "_free_ports", lambda probe, given: [])
    monkeypatch.setattr(cli, "_generate", lambda args, mode, kind, given: ("mission", "layout"))
    monkeypatch.setattr(cli, "_run_test_files",
                        lambda args, mission, layout, given, mode, extra=(): run.update(mode=mode, extra=extra) or 0)
    args = SimpleNamespace(cruise="trial", variant="dive", sets=[], rerun=["tracker", "optimizer"], source=source,
                           start_from=0, rate=None, check=False, test_file=["t.yml"], generate=False, foreground=False)
    assert cli.cmd_replay(args) == 0
    assert run == {"mode": "replay", "extra": extra}
