# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""lamss data convert against a file:// stand-in for the bucket and a stand-in converter that
records its command line: each node of each named session is converted once, with the session's
datum, start and era, each .goby with its goby_logger index; outputs are reused unless --force."""

import json
import shutil
import sys
import textwrap

import pytest

from lamss.data import cli
from test_fetch import CRUISE, _publish

pytestmark = pytest.mark.skipif(shutil.which("zstd") is None, reason="needs zstd")

TOPSIDE, VEHICLE = "20990101T000000", "20990101T000100"
SESSIONS = [
    {"id": TOPSIDE, "node": "ship", "datum": {"lat": 71.1, "lon": -142.4},
     "start": "2099-01-01T00:00:03+00:00", "duration_s": 600.0},
    {"id": TOPSIDE, "node": "buoy", "datum": {"lat": 71.1, "lon": -142.4},
     "start": "2099-01-01T00:00:04+00:00", "duration_s": 600.0},
    {"id": VEHICLE, "node": "auv", "datum": {"lat": 71.2, "lon": -142.5},
     "start": "2099-01-01T00:01:00+00:00", "duration_s": 300.0},
    {"id": TOPSIDE, "node": "ship", "tier": "reference"},
]
FILES = {
    f"raw/ship/{TOPSIDE}/ship_{TOPSIDE}.goby.zst": b"goby log",
    f"raw/ship/{TOPSIDE}/goby_logger_{TOPSIDE}.txt.zst": b"index",
    f"raw/ship/{TOPSIDE}/ship.alog.zst": b"0.1 NAV_X pNav 1\n",
    f"raw/ship/{TOPSIDE}/ship._moos.zst": b"LatOrigin = 71.1\n",
    f"raw/buoy/{TOPSIDE}/buoy.alog.zst": b"0.1 NAV_X pNav 1\n",
    f"raw/auv/{VEHICLE}/auv.alog.zst": b"0.1 NAV_X pNav 1\n",
    f"reference/ship/{TOPSIDE}/ship_{TOPSIDE}.h5.zst": b"h5",
}

FAKE = """\
import json, os, sys
args = sys.argv[1:]
if args == ["--list-inputs"]:
    print("\\n".join(os.environ["FAKE_EXTENSIONS"].split(",")))
    sys.exit(0)
calls = os.environ["FAKE_CALLS"]
inputs = [open(args[i + 1]).read() for i, a in enumerate(args) if a in ("--input", "--index")]
with open(calls, "a") as f:
    f.write(json.dumps({"args": args, "contents": inputs}) + "\\n")
if os.environ.get("FAKE_FAIL"):
    sys.exit(1)
open(args[args.index("--output") + 1], "w").write("converted")
open(args[args.index("--summary") + 1], "w").write("{}")
"""


@pytest.fixture
def setup(tmp_path, monkeypatch):
    remote = tmp_path / "bucket"
    _publish(remote, FILES, SESSIONS)
    monkeypatch.setenv("LAMSS_CRUISE_DATA_URL", remote.as_uri())
    monkeypatch.setenv("LAMSS_CRUISE_DATA_CACHE", str(tmp_path / "cache"))
    root = tmp_path / "root"
    (root / "tb/cruise-data" / CRUISE).mkdir(parents=True)
    (root / "tb/cruise-data" / CRUISE / "scrub.yml").write_text(
        f"cruise: {CRUISE}\ntitle: t\nconvert: {{era: 2019-2020-hybrid}}\nsessions: []\n")
    monkeypatch.setenv("LAMSS_ROOT", str(root))
    fake = tmp_path / "fake_convert"
    fake.write_text(f"#!{sys.executable}\n" + FAKE)
    fake.chmod(0o755)
    monkeypatch.setenv("LAMSS_LOG_CONVERT", str(fake))
    monkeypatch.setenv("FAKE_CALLS", str(tmp_path / "calls.jsonl"))
    monkeypatch.setenv("FAKE_EXTENSIONS", ".goby,.alog")
    return tmp_path


def calls(tmp_path):
    path = tmp_path / "calls.jsonl"
    return [json.loads(l) for l in path.read_text().splitlines()] if path.exists() else []


def option(args, name):
    return [args[i + 1] for i, a in enumerate(args) if a == name]


def test_converts_each_node_of_each_session(setup, capsys):
    assert cli.main(["convert", CRUISE, TOPSIDE, VEHICLE]) == 0
    converted = setup / "cache" / CRUISE / "converted"
    assert capsys.readouterr().out.split() == [
        str(converted / TOPSIDE / "ship.goby"), str(converted / TOPSIDE / "buoy.goby"),
        str(converted / VEHICLE / "auv.goby")]
    by_node = {option(c["args"], "--node")[0]: c for c in calls(setup)}
    assert set(by_node) == {"ship", "buoy", "auv"}

    ship = by_node["ship"]["args"]
    assert option(ship, "--era") == ["2019-2020-hybrid"]
    assert option(ship, "--session") == [TOPSIDE]
    assert option(ship, "--datum-lat") == ["71.1"] and option(ship, "--datum-lon") == ["-142.4"]
    assert option(ship, "--start") == ["2099-01-01T00:00:03+00:00"]
    inputs = option(ship, "--input")
    assert [p.rsplit("/", 1)[-1] for p in inputs] == ["ship.alog", f"ship_{TOPSIDE}.goby"]
    goby = ship.index(inputs[1])
    assert ship[goby + 1] == "--index" and ship[goby + 2].endswith(f"goby_logger_{TOPSIDE}.txt")
    assert by_node["ship"]["contents"] == ["0.1 NAV_X pNav 1\n", "goby log", "index"]
    assert option(by_node["auv"]["args"], "--datum-lat") == ["71.2"]
    assert (converted / TOPSIDE / "ship.json").is_file()


def test_reuses_converted_output_unless_forced(setup):
    assert cli.main(["convert", CRUISE, VEHICLE]) == 0
    assert cli.main(["convert", CRUISE, VEHICLE]) == 0
    assert len(calls(setup)) == 1
    assert cli.main(["convert", CRUISE, VEHICLE, "--force"]) == 0
    assert len(calls(setup)) == 2


def test_node_narrows_and_must_exist(setup):
    assert cli.main(["convert", CRUISE, TOPSIDE, "--node", "buoy"]) == 0
    assert [option(c["args"], "--node") for c in calls(setup)] == [["buoy"]]
    assert cli.main(["convert", CRUISE, TOPSIDE, "--node", "auv"]) == 1


def test_inputs_the_converter_cannot_read_are_left_out(setup, monkeypatch, capsys):
    monkeypatch.setenv("FAKE_EXTENSIONS", ".goby")
    assert cli.main(["convert", CRUISE, TOPSIDE, VEHICLE]) == 0
    assert [option(c["args"], "--node") for c in calls(setup)] == [["ship"]]
    assert [p.rsplit("/", 1)[-1] for p in option(calls(setup)[0]["args"], "--input")] == [
        f"ship_{TOPSIDE}.goby"]
    err = capsys.readouterr().err
    assert "can't read ship.alog yet" in err and "auv 20990101T000100: nothing to convert" in err
    assert cli.main(["convert", CRUISE, VEHICLE]) == 1


def test_failed_conversion_leaves_nothing(setup, monkeypatch):
    monkeypatch.setenv("FAKE_FAIL", "1")
    assert cli.main(["convert", CRUISE, VEHICLE]) == 1
    assert not [p for p in (setup / "cache" / CRUISE).rglob("*") if "converted" in p.parts and p.is_file()]


@pytest.mark.parametrize("argv", [
    ["convert", CRUISE],
    ["convert"],
])
def test_needs_a_cruise_and_a_session(setup, argv):
    with pytest.raises(SystemExit) as e:
        cli.main(argv)
    assert e.value.code == 2


def test_unknown_session_is_an_error(setup, capsys):
    assert cli.main(["convert", CRUISE, "20990102T000000"]) == 1
    assert "no session 20990102T000000" in capsys.readouterr().err


def test_cruise_without_an_era_is_an_error(setup, capsys):
    scrub = setup / "root/tb/cruise-data" / CRUISE / "scrub.yml"
    scrub.write_text(textwrap.dedent(f"""\
        cruise: {CRUISE}
        title: t
        sessions: []
        """))
    assert cli.main(["convert", CRUISE, TOPSIDE]) == 1
    assert "has no convert: era:" in capsys.readouterr().err
    assert calls(setup) == []


def test_needs_lamss_root(setup, monkeypatch):
    monkeypatch.delenv("LAMSS_ROOT")
    assert cli.main(["convert", CRUISE, TOPSIDE]) == 1


def test_every_cruise_in_the_tree_names_an_era():
    from pathlib import Path

    import yaml
    root = Path(__file__).resolve().parents[4]
    rules = sorted(root.glob("*/cruise-data/*/scrub.yml"))
    assert rules
    for path in rules:
        assert yaml.safe_load(path.read_text())["convert"]["era"] in ("2016-moos", "2019-2020-hybrid"), path
