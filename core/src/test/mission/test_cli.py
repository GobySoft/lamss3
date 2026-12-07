# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""`python3 -m lamss.mission` against a fixture checkout."""

import yaml

from conftest import BASIC, write_tree
from lamss.mission.cli import main


def run(root, monkeypatch, capsys, *argv):
    monkeypatch.setenv("LAMSS_ROOT", str(root))
    status = main(list(argv))
    out, err = capsys.readouterr()
    return status, out, err


def test_list(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    status, out, _ = run(tmp_path, monkeypatch, capsys, "list")
    assert status == 0
    assert out.split() == ["trial", "extra", "acomms,", "deep,", "deep_quiet,", "fast,", "quiet"]


def test_list_one_cruise(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    status, out, err = run(tmp_path, monkeypatch, capsys, "list", "trial")
    assert status == 0
    assert "glider/main: interprocess, logging, health, sim_only_thing" in out
    assert "viewer" in err


def test_show_and_explain(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    status, out, _ = run(tmp_path, monkeypatch, capsys, "show", "trial", "fast", "--set", "warp=3")
    assert status == 0
    assert yaml.safe_load(out)["cruise"]["warp"] == 3
    status, out, _ = run(tmp_path, monkeypatch, capsys, "show", "trial", "--explain", "platform.glider.speed")
    assert status == 0
    lines = out.splitlines()
    assert lines[0] == "platform.glider.speed = 0.5"
    assert lines[-1].split() == ["cruise", "Trial.overrides", "speed", "=", "0.5", "<-", "wins",
                                 "extra/missions/cruise/trial/trial.py:7"]


def test_errors_exit_1(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    status, _, err = run(tmp_path, monkeypatch, capsys, "show", "nope")
    assert status == 1
    assert "error: no cruise named 'nope'" in err


def test_explain_patterns_and_all(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    status, out, _ = run(tmp_path, monkeypatch, capsys, "show", "trial", "--explain", "platform.*.speed")
    assert status == 0
    assert out.splitlines() == [
        "platform.glider.speed = 0.5  <- cruise  Trial.overrides (extra/missions/cruise/trial/trial.py:7)"]
    status, out, _ = run(tmp_path, monkeypatch, capsys, "show", "trial", "--explain-all")
    lines = out.splitlines()
    assert status == 0 and lines[0].startswith("mode = sim")
    assert any(l.startswith("platform.glider = Glider ") and "listed Pair.platforms" in l for l in lines)
    status, _, err = run(tmp_path, monkeypatch, capsys, "show", "trial", "--explain", "nope.*")
    assert status == 1 and "no key matches" in err


def test_missions_compile_into_build(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    monkeypatch.setattr("sys.pycache_prefix", None)
    monkeypatch.setattr("sys.dont_write_bytecode", False)
    assert run(tmp_path, monkeypatch, capsys, "list")[0] == 0
    assert not list(tmp_path.rglob("__pycache__"))
    assert list((tmp_path / "build" / "pycache").rglob("glider*.pyc"))


NODE_YML = """
run:
  platform.glider.speed: 0.7
  platform:
    rover: {speed: 9}
  warp: 4
sim:
  warp: 5
"""


def test_node_yml_sets_this_machines_values_under_set(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    (tmp_path / ".lamss" / "node.yml").write_text(NODE_YML)
    status, out, _ = run(tmp_path, monkeypatch, capsys, "show", "trial", "--mode", "run")
    assert status == 0
    shown = yaml.safe_load(out)
    # rover is in no fleet here, so its setting is skipped
    assert shown["platform"]["glider"]["speed"] == 0.7 and shown["cruise"]["warp"] == 4
    status, out, _ = run(tmp_path, monkeypatch, capsys, "show", "trial")
    assert yaml.safe_load(out)["cruise"]["warp"] == 5
    status, out, _ = run(tmp_path, monkeypatch, capsys, "show", "trial", "--mode", "run",
                         "--set", "warp=6", "--explain", "warp")
    assert status == 0
    assert [l.split()[0] for l in out.splitlines()[1:]][-2:] == ["node", "set"]
    assert "<- wins" in out.splitlines()[-1]


def test_node_yml_settings_go_under_a_mode(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    (tmp_path / ".lamss" / "node.yml").write_text("warp: 4\n")
    status, _, err = run(tmp_path, monkeypatch, capsys, "show", "trial")
    assert status != 0 and "the settings under sim:, run:, replay:" in err


def test_node_yml_platform_is_the_default_platform_at_run_time(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    (tmp_path / ".lamss" / "node.yml").write_text(
        "platform: glider\nrun:\n  platform_settings:\n    speed: 0.9\n    subsystem.main.component.logging.level: TRACE\n")
    status, out, _ = run(tmp_path, monkeypatch, capsys, "show", "trial", "--mode", "run")
    glider = yaml.safe_load(out)["platform"]["glider"]
    assert glider["speed"] == 0.9 and glider["subsystem"]["main"]["component"]["logging"]["level"] == "TRACE"
    generated = []
    monkeypatch.setattr("lamss.mission.render.generate",
                        lambda mission, layout, platforms=(), subsystems=(): generated.append(list(platforms)))
    assert run(tmp_path, monkeypatch, capsys, "generate", "trial", "--mode", "run")[0] == 0
    assert run(tmp_path, monkeypatch, capsys, "generate", "trial", "--mode", "run", "--platform", "topside")[0] == 0
    assert run(tmp_path, monkeypatch, capsys, "generate", "trial")[0] == 0
    assert generated == [["glider"], ["topside"], []]


def test_node_yml_platform_settings_need_a_platform(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    (tmp_path / ".lamss" / "node.yml").write_text("run:\n  platform_settings: {speed: 0.9}\n")
    status, _, err = run(tmp_path, monkeypatch, capsys, "show", "trial", "--mode", "run")
    assert status != 0 and "platform_settings needs platform:" in err
