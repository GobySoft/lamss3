# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""`lamss mission visualize` on the mbat cruise: the hydroman variant's substitution of Macrura and
the `nav` subsystem it adds, and the relations between the platforms and subsystems."""

import re
from pathlib import Path

import pytest

from lamss.mission import graph, resolve
from lamss.mission.cli import load_registry
from lamss.mission.workspace import active_toolboxes

ROOT = Path(__file__).resolve().parents[4]


@pytest.fixture
def registry(monkeypatch):
    monkeypatch.setenv("LAMSS_ROOT", str(ROOT))
    return load_registry()


def line_of(text, key):
    return next(line for line in text.splitlines() if line.strip().startswith(f'"{key}" ['))


def test_hydroman_substitution_and_nav(registry):
    if "hydroman" not in active_toolboxes(ROOT):
        pytest.skip("the hydroman variant needs the hydroman toolbox")
    text = graph.to_dot(resolve(registry, "mbat", "hydroman"), baseline=resolve(registry, "mbat"))
    assert "Macrura → MacruraHydroMAN (hydroman)" in line_of(text, "platform.macrura")
    nav = line_of(text, "platform.macrura.subsystem.nav")
    assert "added by hydroman" in nav
    assert '"cluster_platform.macrura.subsystem.nav"' in text
    assert ">HydroMAN<" in line_of(text, "platform.macrura.subsystem.nav.component.hydroman")
    assert "added by hydroman" in line_of(text, "platform.macrura.subsystem.frontseat_sim.component.dvl_sim")
    # inside the added subsystem only the subsystem itself says so
    assert "added by" not in line_of(text, "platform.macrura.subsystem.nav.component.logging")


def test_relations(registry):
    text = graph.to_dot(resolve(registry, "mbat", "two_auv"))
    found = {(a, b): attrs for a, b, attrs in re.findall(r'^\s*"([^"]+)" -> "([^"]+)"(.*);$', text, re.M)}
    assert 'label="topside"' in found[("platform.unicorn", "platform.resolution")]
    assert "moos_link: 17 in, 3 out" in found[("platform.macrura.subsystem.main",
                                               "platform.macrura.subsystem.sensor_sim")]
    assert 'label="bathymetry"' in found[("environment", "platform.unicorn.subsystem.frontseat_sim")]
    acomms = "platform.{}.subsystem.main.component.acomms"
    assert "slot 3: unicorn → resolution" in found[(acomms.format("resolution"), acomms.format("unicorn"))]
