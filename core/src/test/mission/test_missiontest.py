# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""`lamss mission test` on the fixtures/goby checkout: two platforms, each with its own gobyd,
checked by a goby test file that uses the generated endpoints, fixture and -D values."""

import json
import shutil
import socket
import subprocess
from pathlib import Path

import pytest
import yaml

from lamss.mission import missiontest
from lamss.mission.cli import main

FIXTURE = Path(__file__).parent / "fixtures" / "goby"


def goby_test_available() -> bool:
    if not (shutil.which("goby") and shutil.which("gobyd") and shutil.which("supervisord")):
        return False
    return subprocess.run(["goby", "test", "--help"], capture_output=True).returncode == 0


needs_goby = pytest.mark.skipif(not goby_test_available(), reason="needs goby test, gobyd, supervisord")


@pytest.fixture
def checkout(tmp_path, monkeypatch):
    root = tmp_path / "c"
    shutil.copytree(FIXTURE, root)
    monkeypatch.setenv("LAMSS_ROOT", str(root))
    return root


def test_free_port_base_skips_ports_in_use():
    with socket.socket() as s:
        s.bind(("", 0))
        busy = s.getsockname()[1]
        base = missiontest.free_port_base(3)
        assert busy not in range(base, base + 3)
        assert missiontest.PORT_RANGE[0] <= base < missiontest.PORT_RANGE[1]


@needs_goby
def test_pass_with_generated_endpoints_and_defines(checkout, tmp_path, capsys):
    report = tmp_path / "report.json"
    assert main(["test", "pair", "--", "-o", "JSON", "--output_file", str(report)]) == 0
    assert json.loads(report.read_text())["result"] == "PASS"
    # the mission's web page is printed before the test, as the mission itself prints it
    web = [line.strip() for line in capsys.readouterr().out.splitlines() if line.strip().startswith("web:")]
    log = next((checkout / "core/missions/run/pair_test/goby_test").rglob("mission_*.log")).read_text()
    assert len(web) == 1 and web[0] in log
    include = yaml.safe_load((checkout / "core/missions/build/pair_test/test/mission.yml").read_text())
    assert [e["name"] for e in include["endpoint"]] == ["alpha_main", "beta_main"]
    assert include["fixture"][0]["ready"]["output_regex"] == [missiontest.READY]
    assert not _running(checkout)


@needs_goby
def test_failing_expectation_exits_1(checkout, tmp_path):
    failing = tmp_path / "failing.yml"
    failing.write_text(yaml.safe_dump({"test": {"name": "beta hears alpha", "run": [{
        "name": "crossed",
        "publish": [{"endpoint": "alpha_main", "group": "g", "type": "JSON/X", "value": "{}", "delay": 0.5}],
        "expect": [{"endpoint": "beta_main", "group": "g", "timeout": 1.5}]}]}}))
    assert main(["test", "pair", "--test-file", str(failing), "--instance", "failing"]) == 1
    assert not _running(checkout)


def test_no_test_files(checkout, capsys):
    shutil.rmtree(checkout / "core/missions/cruise/pair/test")
    assert main(["test", "pair"]) == 1
    assert "has no test files" in capsys.readouterr().err


def test_test_file_cannot_take_the_include_name(checkout, tmp_path, capsys):
    named = tmp_path / "mission.yml"
    named.write_text("test: {name: x, run: []}\n")
    assert main(["test", "pair", "--test-file", str(named), "--instance", "named"]) == 1
    assert "cannot be named mission" in capsys.readouterr().err
    assert not _running(checkout)


def test_defines(checkout):
    from lamss.mission import render, resolve, workspace
    from lamss.mission.registry import Registry
    registry = Registry(workspace.toolboxes(checkout)).load()
    mission = resolve(registry, "pair", sets=["port_base=31000"])
    layout = render.layout_for(mission, checkout, checkout / "build" / "usr", "x")
    d = missiontest.defines(mission, layout, render.select(mission))
    assert d["LAMSS_CRUISE"] == "pair" and d["CRUISE_port_base"] == "31000"
    assert d["CRUISE_datum_lat"] == "0.0" and d["PLATFORM_alpha_type"] == "platform"
    assert d["RUN_beta_main"].endswith("run/x/beta/main")


def test_fixture_starts_the_mode_tested(checkout):
    """`lamss mission replay --test-file` runs its test files against the replay, not a simulation."""
    import shlex
    from lamss.mission import render, resolve, workspace
    from lamss.mission.registry import Registry
    registry = Registry(workspace.toolboxes(checkout)).load()
    mission = resolve(registry, "pair")
    layout = render.layout_for(mission, checkout, checkout / "build" / "usr", "x")
    sim = shlex.split(missiontest.fixture(mission, layout, ["pair"], 10)["command"])
    replay = shlex.split(missiontest.fixture(mission, layout, ["pair", "--from", "rec"], 10, "replay")["command"])
    assert sim[4:6] == ["sim", "pair"]
    assert replay[4:8] == ["replay", "pair", "--from", "rec"] and "--execute" in replay


def _running(root: Path) -> bool:
    for proc in Path("/proc").iterdir():
        try:
            if proc.name.isdigit() and f"LAMSS_ROOT={root}".encode() in (proc / "environ").read_bytes().split(b"\0"):
                return True
        except OSError:
            pass
    return False
