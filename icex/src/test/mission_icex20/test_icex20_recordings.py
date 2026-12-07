# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The paper's six ICEX20 sessions as variants: each names its recording (datum, start, the logs it
pairs and the platform each plays into), and in replay mode the fleet runs nothing that transmits,
tracks, commands or simulates. Generating a replay from stand-in converted logs plays each one
aligned to the session's start. No recorded data is needed."""

import shutil
from pathlib import Path

import pytest

from lamss.mission import Registry, resolve
from lamss.mission.cli import main
from lamss.mission.workspace import active_toolboxes, toolboxes

ROOT = Path(__file__).resolve().parents[4]
INSTANCE = "icex20_recordings_check"
DATUM_10 = {"lat": 71.17911, "lon": -142.40474}
DATUM_11 = {"lat": 71.17733, "lon": -142.40413}

# variant: topside session, the vehicle's archive node and session, its offset from the topside's
# start, the buoy that stood in for macrura, datum
SESSIONS = {
    "fixed_h1_updated": ("20200310T173011", "macrura-emulator", "20200310T173014", -1, "h1", DATUM_10),
    "fixed_h1_baseline": ("20200310T183215", "macrura-emulator", "20200310T183215", -4, "h1", DATUM_10),
    "fixed_h2_updated": ("20200310T204450", "macrura-emulator", "20200310T204506", 11, "h2", DATUM_10),
    "fixed_h2_baseline": ("20200310T232646", "macrura-emulator", "20200310T232812", 82, "h2", DATUM_10),
    "tethered": ("20200311T184943", "macrura", "20200311T183227", -1041, None, DATUM_11),
    "untethered": ("20200311T230306", "macrura", "20200311T233013", 1622, None, DATUM_11),
}

# components that transmit, command, track or simulate
NEVER_IN_REPLAY = {"acomms", "icex_tracker", "icex_optimizer", "icex_sim", "net_sim", "bellhop",
                   "modem_range", "mission_manager", "ivp", "frontseat", "frontseat_sim", "auv_behaviors",
                   "icex_nav", "node_report", "gps_sim", "dvl_sim", "hydroman", "hydroman_client"}


@pytest.fixture(scope="module")
def registry():
    return Registry(toolboxes(ROOT)).load()


def gui():
    return "gui" in active_toolboxes(ROOT)


@pytest.mark.parametrize("variant", SESSIONS)
def test_each_session_names_its_recording(registry, variant):
    topside, node, session, offset, buoy, datum = SESSIONS[variant]
    cruise = resolve(registry, "icex20", variant, "replay").to_dict()["cruise"]
    assert cruise["datum"] == datum
    recording = cruise["recording"]
    assert (recording["archive"], recording["session"]) == ("2020-03-icex20", topside)
    nodes = [(n["node"], n["session"], n["platform"], n["offset"]) for n in recording["nodes"]]
    assert nodes == [("sea_dragon", topside, "sea_dragon", 0), (node, session, "macrura", offset)]
    label = recording["nodes"][1]["label"]
    assert (buoy in label and "as macrura" in label) if buoy else label is None


@pytest.mark.parametrize("variant", [None, "hydroman", *SESSIONS])
def test_nothing_that_transmits_runs_in_replay(registry, variant):
    m = resolve(registry, "icex20", variant, "replay")
    subsystems = {f"{p.name}/{s.name}": [c.name for c in s.components]
                  for p in m.platforms for s in p.resolved_subsystems}
    nav = ["macrura/nav"] if variant == "hydroman" else []
    assert sorted(subsystems) == sorted(["sea_dragon/main", "macrura/main"] + nav)
    for name, components in subsystems.items():
        assert not NEVER_IN_REPLAY & set(components), name
    viewer = ["viewer"] if gui() else []
    assert subsystems["sea_dragon/main"] == ["interprocess", "health", "logging", "view_message", *viewer,
                                             "replay", *(["displays"] if gui() else [])]
    assert subsystems["macrura/main"] == ["interprocess", "health", "logging", "view_message", "replay", *viewer]
    gateway = m.to_dict()["platform"]["sea_dragon"]["subsystem"]["main"]["component"]["interprocess"]
    assert gateway["gateway_plugins"] == ["liblamss_virtual_ocean_moos_gateway_plugin.so",
                                          "liblamss_icex_moos_gateway_plugin.so"]


def test_replay_plays_each_converted_log_from_the_session_start(monkeypatch, tmp_path):
    topside, node, session, offset, _, _ = SESSIONS["tethered"]
    converted = tmp_path / "2020-03-icex20" / "converted"
    logs = {"sea_dragon": converted / topside / "sea_dragon.goby", "macrura": converted / session / f"{node}.goby"}
    for log in logs.values():
        log.parent.mkdir(parents=True, exist_ok=True)
        log.write_bytes(b"")
    monkeypatch.setenv("LAMSS_ROOT", str(ROOT))
    monkeypatch.setenv("LAMSS_CRUISE_DATA_CACHE", str(tmp_path))
    build = ROOT / "icex" / "missions" / "build" / INSTANCE
    try:
        assert main(["replay", "icex20", "tethered", "--generate", "--instance", INSTANCE, "--rate", "4",
                     "--start-from", "60"]) == 0
        for platform, log in logs.items():
            config = (build / platform / "main" / "goby_playback.pb.cfg").read_text()
            assert f'input_file: "{log}"' in config and "rate: 4.0" in config
            # macrura's log started 1041 s before the topside's
            start = 60 + (1041 if platform == "macrura" else 0)
            assert f"start_from_offset: {start}\n" in config
    finally:
        shutil.rmtree(build, ignore_errors=True)


def test_the_map_says_which_buoy_played_macrura(monkeypatch, tmp_path):
    if not gui():
        pytest.skip("the map is the gui toolbox's goby_liaison")
    monkeypatch.setenv("LAMSS_ROOT", str(ROOT))
    build = ROOT / "icex" / "missions" / "build" / INSTANCE
    try:
        assert main(["generate", "icex20", "fixed_h2_updated", "--mode", "replay", "--instance", INSTANCE,
                     "--set", "platform.sea_dragon.subsystem.main.component.viewer.map_overlays=true"]) == 0
        liaison = (build / "sea_dragon" / "main" / "goby_liaison.pb.cfg").read_text()
        assert 'label: "buoy h2 (modem at 30 m) as macrura"' in liaison
        assert 'relative_to: "macrura"' in liaison
        overlays = ["platform.sea_dragon.subsystem.main.component.viewer.map_overlays=true"]
        viewer = resolve(Registry(toolboxes(ROOT)).load(), "icex20", "fixed_h2_updated", "sim", overlays).to_dict()[
            "platform"]["sea_dragon"]["subsystem"]["main"]["component"]["viewer"]
        assert viewer["labels"] == []
    finally:
        shutil.rmtree(build, ignore_errors=True)
