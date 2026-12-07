# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The viewer's map overlays: with `map_overlays` on, goby_liaison gets the datum as app.geodesy, the
cruise's op box and gateway buoy as features, an x/y grid covering the op box and the style for
tracks; with it off the configuration is what it was before overlays existed. `auto` asks the
installed goby_liaison whether it knows map features."""

import re
from pathlib import Path

import pytest

from lamss.mission import MissionError, Registry, Toolbox, render, resolve

ROOT = Path(__file__).resolve().parents[4]
VIEWER = "platform.topside.subsystem.main.component.viewer"
# the example cruise with an op box and a gateway buoy
BOXED = """from lamss.mission import *
from missions.cruise.example import Example
class Boxed(Example):
    params = {"op_box": [[-1200, -300], [-1200, 300], [1200, 300], [1200, -300]],
              "gateway_buoy": {"x": 10, "y": -20}}
"""

# goby_liaison.pb.cfg of the example cruise before map overlays, less its run directory
BEFORE = """app {
  glog_config { tty_verbosity: WARN }
}
interprocess {
  platform: "topside"
  socket_name: "RUN/gobyd"
}

http_address: "localhost"
http_port: 50000
additional_wt_http_params: "--accesslog=RUN/liaison_access.log"
pb_commander_config {
  sqlite3_database: "RUN/liaison_commander.db"
  # pAcommsHandler's acks and expiries of queued messages, as the gateway republishes them
  notify_subscribe {
    type_regex: ".*"
    group_regex: "^lamss::moos::ACOMMS_ACK_ORIGINAL$"
    background_color { r: 100 g: 200 b: 100 }
  }
  notify_subscribe {
    type_regex: ".*"
    group_regex: "^lamss::moos::ACOMMS_EXPIRE$"
    background_color { r: 200 g: 100 b: 100 }
  }
}
pb_map_config {
  initial_lat: 42.358
  initial_lon: -71.087
  initial_zoom: 12
  show_age: true
  show_depth: true
  source { kind: NODE_STATUS }
}
"""


def registry(tmp_path):
    cruise = tmp_path / "extra" / "missions" / "cruise" / "boxed" / "boxed.py"
    cruise.parent.mkdir(parents=True, exist_ok=True)
    cruise.write_text(BOXED)
    return Registry([Toolbox(t, ROOT / t / "missions") for t in ("core", "gui")]
                    + [Toolbox("extra", tmp_path / "extra" / "missions")]).load()


def liaison_config(tmp_path, sets=(), cruise="example"):
    mission = resolve(registry(tmp_path), cruise, sets=list(sets))
    layout = render.Layout(ROOT, tmp_path / "usr", tmp_path / "missions", "example")
    render.generate(mission, layout)
    out = (layout.build / "topside" / "main" / "goby_liaison.pb.cfg").read_text()
    out = out.replace(str(layout.subsystem_run("topside", "main")), "RUN")
    return re.sub(r'socket_name: ".*"', 'socket_name: "RUN/gobyd"', out)


def fake_liaison(directory, example_config):
    directory.mkdir(parents=True, exist_ok=True)
    path = directory / "goby_liaison"
    path.write_text(f"#!/bin/sh\necho '{example_config}'\n")
    path.chmod(0o755)
    return str(path)


def test_overlays_off_leaves_the_configuration_unchanged(tmp_path):
    assert liaison_config(tmp_path, [f"{VIEWER}.map_overlays=false"]) == BEFORE
    assert liaison_config(tmp_path, [f"{VIEWER}.map_overlays=false"], cruise="boxed") == BEFORE


def test_overlays_on_draw_the_op_box_buoy_grid_and_tracks(tmp_path):
    out = liaison_config(tmp_path, [f"{VIEWER}.map_overlays=true"], cruise="boxed")
    assert "  geodesy { lat_origin: 42.358 lon_origin: -71.087 }\n" in out
    assert 'style { name_regex: "_track_" colour: "#ff1e1e" symbol: DIAMOND }' in out
    assert 'id: "op_box"' in out and 'layer: "Op area"' in out and "closed: true" in out
    assert "point { x: -1200 y: -300 }" in out and "point { x: 1200 y: 300 }" in out
    assert 'id: "gateway_buoy"' in out and "part { point { x: 10 y: -20 } }" in out
    # 1200 m rounded up to the 500 m spacing
    assert "grid { spacing: 500 extent: 1500 }" in out


def test_overlays_without_op_box_or_buoy(tmp_path):
    out = liaison_config(tmp_path, [f"{VIEWER}.map_overlays=true", f"{VIEWER}.map_grid_spacing=200",
                                    f"{VIEWER}.map_grid_extent=900"])
    assert "geodesy {" in out and 'name_regex: "_track_"' in out
    assert "feature {" not in out
    assert "grid { spacing: 200 extent: 1000 }" in out


def test_grid_widens_its_spacing_over_a_large_op_box(tmp_path):
    out = liaison_config(tmp_path, [f"{VIEWER}.map_overlays=true",
                                    "op_box=[[-100000, -100000], [100000, 100000]]"], cruise="boxed")
    assert "grid { spacing: 5000 extent: 100000 }" in out


def test_auto_follows_the_installed_goby_liaison(tmp_path, monkeypatch):
    new = fake_liaison(tmp_path / "new", 'feature_group_regex: "^goby::middleware::map::feature$"')
    old = fake_liaison(tmp_path / "old", "pb_map_config {")
    monkeypatch.setenv("PATH", str(Path(new).parent), prepend=":")
    assert "geodesy {" in liaison_config(tmp_path / "on", cruise="boxed")
    monkeypatch.setenv("PATH", str(Path(old).parent), prepend=":")
    assert liaison_config(tmp_path / "off", cruise="boxed") == BEFORE
    monkeypatch.setenv("PATH", str(tmp_path / "none"))
    assert liaison_config(tmp_path / "none", cruise="boxed") == BEFORE


def test_map_overlays_must_be_auto_true_or_false(tmp_path):
    with pytest.raises(MissionError, match="map_overlays must be auto, true or false"):
        resolve(registry(tmp_path), "example", sets=[f"{VIEWER}.map_overlays=sometimes"])


def test_commander_sends_nothing_in_a_replay(tmp_path):
    """The Commander offers the cruise's commands where the subsystem has acomms, never in a replay."""
    from types import SimpleNamespace
    for mode, commander in (("sim", True), ("replay", False)):
        mission = resolve(registry(tmp_path), "example", mode=mode)
        subsystem = next(s for p in mission.platforms if p.name == "topside" for s in p.resolved_subsystems)
        viewer = next(c for c in subsystem.components if c.name == "viewer")
        subsystem.components.append(SimpleNamespace(name="acomms"))
        assert viewer.derived()["commander"] is commander
