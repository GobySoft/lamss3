# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""`lamss mission visualize`: the DOT text drawn from a resolved mission, and the command that
writes it and renders it with Graphviz when `dot` is installed.

Golden files live in fixtures/visualize_expected. After an intended change, regenerate them with
LAMSS_UPDATE_GOLDEN=1 and review the diff (render one with `dot -Tsvg` to look at it)."""

import os
import re
import shutil
import subprocess
import sys
import textwrap
from pathlib import Path

import pytest

from conftest import BASIC, write_tree
from lamss.mission import MissionError, Registry, Toolbox, graph, resolve
from lamss.mission.cli import main

HERE = Path(__file__).parent
ROOT = HERE.resolve().parents[3]
EXPECTED = HERE / "fixtures" / "visualize_expected"
HAS_DOT = shutil.which("dot") is not None


def golden(name, text):
    path = EXPECTED / name
    if os.environ.get("LAMSS_UPDATE_GOLDEN"):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    assert text == path.read_text(encoding="utf-8")


def dot(mission, *args, **kwargs):
    return graph.to_dot(mission, *args, **kwargs)


def edges(text):
    return re.findall(r'^\s*"([^"]+)" -> "([^"]+)"(.*);$', text, re.M)


def nodes(text):
    return re.findall(r'^\s*"([^"]+)" \[', text, re.M)


# golden files


def test_golden_core_example():
    # core alone: the topside's optional viewer is left out, and drawn greyed
    mission = resolve(Registry([Toolbox("core", ROOT / "core" / "missions")]).load(), "example")
    golden("example.dot", dot(mission))


def test_golden_fixture_tree(tree):
    golden("trial.dot", dot(resolve(tree(), "trial")))


def test_golden_fixture_variant(tree):
    registry = tree()
    mission = resolve(registry, "trial", "deep_quiet")
    golden("trial_deep_quiet.dot", dot(mission, baseline=resolve(registry, "trial")))


def test_same_text_whatever_the_hash_seed(tmp_path):
    write_tree(tmp_path, BASIC)
    env = dict(os.environ, LAMSS_ROOT=str(tmp_path),
               PYTHONPATH=os.pathsep.join([str(ROOT / "core" / "src" / "python")] + sys.path))
    texts = set()
    for seed in ("1", "2", "3"):
        result = subprocess.run([sys.executable, "-m", "lamss.mission", "visualize", "trial",
                                 "deep_quiet", "-o", "-"], env=dict(env, PYTHONHASHSEED=seed),
                                capture_output=True, text=True, cwd=tmp_path)
        assert result.returncode == 0, result.stderr
        texts.add(result.stdout)
    assert texts == {(EXPECTED / "trial_deep_quiet.dot").read_text(encoding="utf-8")}


# what is drawn


def test_variant_substitution_and_additions(tree):
    registry = tree()
    text = dot(resolve(registry, "trial", "deep_quiet"), baseline=resolve(registry, "trial"))
    assert "Glider → GliderDeepQuiet (deep_quiet)" in text
    acomms = next(line for line in text.splitlines() if '"platform.glider.subsystem.main.component.acomms" [' in line)
    assert "added by deep_quiet" in acomms and "port: 12000" in acomms
    assert "platform.glider.subsystem.main.component.health" not in text
    text = dot(resolve(registry, "trial", "fast"), baseline=resolve(registry, "trial"))
    assert "Trial → TrialFast (fast)" in text


def test_sim_only_and_left_out_optional(tree):
    text = dot(resolve(tree(), "trial"))
    sim_only = next(line for line in text.splitlines() if '.component.sim_only_thing" [' in line)
    assert "sim only" in sim_only and "dashed" in sim_only
    assert '"platform.topside.subsystem.main.optional.viewer" [' in text
    assert "optional, left out" in text


def test_non_default_parameters(tree):
    text = dot(resolve(tree(), "trial"))
    topside_logging = next(line for line in text.splitlines()
                           if '"platform.topside.subsystem.main.component.logging" [' in line)
    assert "level: WARN" in topside_logging and "dir: log" not in topside_logging
    all_params = dot(resolve(tree(), "trial"), params="all")
    assert "dir: log" in all_params
    assert "level:" not in dot(resolve(tree(), "trial"), params="none")


def test_depth(tree):
    mission = resolve(tree(), "trial")
    drawn = nodes(dot(mission, depth="subsystem"))
    assert "platform.glider.subsystem.main" in drawn
    assert not any(".component." in n for n in drawn)
    drawn = nodes(dot(mission, depth="component"))
    assert "platform.glider.subsystem.main.component.logging" in drawn
    assert not any(".process." in n for n in drawn)
    drawn = nodes(dot(mission, depth="platform"))
    assert not any(".subsystem." in n for n in drawn)
    with pytest.raises(MissionError, match="depth must be one of"):
        dot(mission, depth="deep")


def test_explain_puts_files_in_tooltips(tree):
    text = dot(resolve(tree(), "trial"), explain=True)
    assert "class Glider: extra/missions/platform/auv/glider/glider.py:" in text
    assert "listed in Pair.platforms: extra/missions/fleet/pair/pair.py:" in text


RELATIONS = {
    "platform/topside/ship/ship.py": """
        from lamss.mission import Subsystem
        from missions.component.acomms.udp import UdpAcomms
        from missions.component.interprocess import Interprocess
        from missions.component.moos_link import MoosLink
        from missions.platform.topside import Topside
        class Ship(Topside):
            params = {"modem_id": 1}
            components = Topside.components + [UdpAcomms]
            subsystems = [Subsystem("main"),
                          Subsystem("deck", [Interprocess, MoosLink(inputs=["NAV_X", "NAV_Y"])])]
        """,
    "platform/auv/sub/sub.py": """
        from missions.component.acomms.udp import UdpAcomms
        from missions.platform.auv import Auv
        class Sub(Auv):
            params = {"modem_id": 4}
            components = Auv.components + [UdpAcomms]
        """,
    "fleet/pair/pair.py": """
        from lamss.mission import Fleet
        from missions.platform.topside.ship import Ship
        from missions.platform.auv.sub import Sub
        class Pair(Fleet):
            platforms = [Ship, Sub(topside="ship"), Sub("sub2", modem_id=3, topside="ship")]
        """,
    "environment/sea/sea.py": """
        from lamss.mission import Environment
        from missions.component.view_message import ViewMessage
        class Sea(Environment):
            components = [ViewMessage]
            subsystem = "deck"
        """,
    "cruise/trial/trial.py": """
        from lamss.mission import Cruise
        class Trial(Cruise):
            fleet = "pair"
            environment = "sea"
            params = {"acomms": {"messages": [], "slot": {"seconds": 12, "rate": {"auv": 1}}}}
        """,
}


@pytest.fixture
def relations(tmp_path):
    for rel, text in RELATIONS.items():
        path = tmp_path / "extra" / "missions" / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(textwrap.dedent(text))
    registry = Registry([Toolbox("core", ROOT / "core" / "missions"),
                         Toolbox("extra", tmp_path / "extra" / "missions")]).load()
    return resolve(registry, "trial")


def test_relations(relations):
    found = {(a, b): attrs for a, b, attrs in edges(dot(relations))}
    acomms = "platform.{}.subsystem.main.component.acomms"
    ship_sub = found[(acomms.format("ship"), acomms.format("sub"))]
    assert "slot 1: ship → all, rate 0, 12 s\\nslot 2: sub → ship, rate 1, 12 s" in ship_sub
    assert 'dir="both"' in ship_sub
    assert "slot 3: sub2 → ship" in found[(acomms.format("ship"), acomms.format("sub2"))]
    assert 'label="topside"' in found[("platform.sub", "platform.ship")]
    assert 'label="moos_link: 2 in, 0 out"' in found[("platform.ship.subsystem.main",
                                                     "platform.ship.subsystem.deck")]
    assert 'label="view_message"' in found[("environment", "platform.ship.subsystem.deck")]


def test_relations_follow_depth_and_selection(relations):
    found = {(a, b) for a, b, _ in edges(dot(relations, depth="subsystem"))}
    assert ("platform.ship.subsystem.main", "platform.sub.subsystem.main") in found
    text = dot(relations, platforms=["sub"])
    found = {(a, b) for a, b, _ in edges(text)}
    assert ("platform.sub", "platform.ship (not shown)") in found
    assert ("platform.ship.subsystem.main.component.acomms",
            "platform.sub.subsystem.main.component.acomms") not in found
    assert not any(a.startswith("platform.sub2") or b.startswith("platform.sub2") for a, b in found)
    assert "platform.ship (not shown)" in nodes(text)
    with pytest.raises(MissionError, match="no platform 'nope'"):
        dot(relations, platforms=["nope"])


# the command


def run(root, monkeypatch, capsys, *argv):
    monkeypatch.setenv("LAMSS_ROOT", str(root))
    monkeypatch.chdir(root)
    status = main(list(argv))
    out, err = capsys.readouterr()
    return status, out, err


def test_without_graphviz_writes_only_dot(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    monkeypatch.setattr(graph.shutil, "which", lambda name: None)
    status, _, err = run(tmp_path, monkeypatch, capsys, "visualize", "trial", "fast")
    assert status == 0
    assert (tmp_path / "trial_fast.dot").is_file()
    assert not (tmp_path / "trial_fast.svg").exists()
    assert "dot is not installed" in err and graph.INSTALL in err
    status, _, err = run(tmp_path, monkeypatch, capsys, "visualize", "trial", "-o", "out/t.dot")
    assert status == 0 and (tmp_path / "out" / "t.dot").is_file() and "not installed" not in err


def test_output_options(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    status, out, _ = run(tmp_path, monkeypatch, capsys, "visualize", "trial", "--set", "warp=7",
                         "--mode", "run", "-o", "-")
    assert status == 0
    assert out.startswith('digraph "trial" {') and "warp: 7" in out and "trial (run)" in out
    assert "sim_only_thing" not in out and '"environment"' not in out
    status, _, err = run(tmp_path, monkeypatch, capsys, "visualize", "trial", "-o", "t.gif")
    assert status == 1 and "cannot tell the format of t.gif" in err


@pytest.mark.skipif(not HAS_DOT, reason="Graphviz's dot is not installed")
def test_renders_with_graphviz(tmp_path, monkeypatch, capsys):
    write_tree(tmp_path, BASIC)
    for name in ("trial.svg", "trial.png", "trial.pdf"):
        status, _, err = run(tmp_path, monkeypatch, capsys, "visualize", "trial", "-o", name)
        assert status == 0, err
        assert (tmp_path / name).stat().st_size > 0
    assert (tmp_path / "trial.svg").read_text().lstrip().startswith("<?xml")


@pytest.mark.skipif(not HAS_DOT, reason="Graphviz's dot is not installed")
def test_siblings_are_drawn_in_order_top_down(relations):
    mission = relations
    plain = subprocess.run(["dot", "-Tplain"], input=dot(mission), capture_output=True, text=True,
                           check=True).stdout
    y = {p[1].strip('"'): float(p[3]) for p in (line.split() for line in plain.splitlines())
         if p[0] == "node"}
    groups = [[p.path for p in mission.platforms]]
    for p in mission.platforms:
        groups.append([s.path for s in p.resolved_subsystems])
        for s in p.resolved_subsystems:
            groups.append([c.path for c in s.components])
            for c in s.components:
                groups.append([f"{c.path}.process.{q.name}" for q in c.active_processes()])
    for keys in groups:
        assert [y[k] for k in keys] == sorted((y[k] for k in keys), reverse=True), keys
