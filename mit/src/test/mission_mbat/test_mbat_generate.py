# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Plan 10's reproducibility check: generating the mbat cruise (and its variants) twice gives
byte-identical output, so no timestamps or unordered dicts reach the configurations."""

import shutil
from pathlib import Path

import pytest

from lamss.mission.cli import main
from lamss.mission.workspace import active_toolboxes

ROOT = Path(__file__).resolve().parents[4]
INSTANCE = "mbat_generate_check"


@pytest.mark.parametrize("variant", [[], ["ci"], ["two_auv"], ["spermwhale"], ["morpheus"], ["netsim"],
                                     ["displays"]],
                         ids=["mbat", "ci", "two_auv", "spermwhale", "morpheus", "netsim", "displays"])
def test_generating_mbat_twice_is_byte_identical(monkeypatch, variant):
    if "displays" in variant and "gui" not in active_toolboxes(ROOT):
        pytest.skip("the displays variant needs the gui toolbox")
    monkeypatch.setenv("LAMSS_ROOT", str(ROOT))
    build = ROOT / "mit" / "missions" / "build" / INSTANCE
    try:
        assert main(["generate", "mbat", *variant, "--instance", INSTANCE]) == 0
        first = {p: p.read_bytes() for p in build.rglob("*") if p.is_file()}
        assert main(["generate", "mbat", *variant, "--instance", INSTANCE]) == 0
        second = {p: p.read_bytes() for p in build.rglob("*") if p.is_file()}
        assert first and first == second
    finally:
        shutil.rmtree(build, ignore_errors=True)


HUXLEY = "platform.{0}.subsystem.main.component.frontseat.huxley_address=mvc.example"


def generate_run(monkeypatch, platform, *args):
    monkeypatch.setenv("LAMSS_ROOT", str(ROOT))
    return main(["generate", "mbat", *args, "--mode", "run", "--platform", platform,
                 "--instance", INSTANCE])


def test_run_vehicle_talks_to_the_real_frontseat_and_modem(monkeypatch):
    build = ROOT / "mit" / "missions" / "build" / INSTANCE
    try:
        assert generate_run(monkeypatch, "macrura", "--set", HUXLEY.format("macrura")) == 0
        moos = (build / "macrura" / "main" / "last.moos").read_text()
        assert 'huxley_tcp_address: "mvc.example"' in moos and "huxley_tcp_port: 29500" in moos
        assert "accepting_commands_hook: BFCTL_TRIGGER" in moos
        assert "driver_type: DRIVER_WHOI_MICROMODEM" in moos and 'serial_port: "/dev/ttyUSB3"' in moos
        assert not (build / "macrura" / "frontseat_sim").exists()
    finally:
        shutil.rmtree(build, ignore_errors=True)


def test_run_topside_needs_no_vehicle_settings(monkeypatch):
    build = ROOT / "mit" / "missions" / "build" / INSTANCE
    try:
        assert generate_run(monkeypatch, "resolution") == 0
        moos = (build / "resolution" / "main" / "last.moos").read_text()
        assert 'serial_port: "/dev/ttyUSB0"' in moos and 'nvram_cfg: "GPS,1"' in moos
        assert generate_run(monkeypatch, "resolution", "two_auv") == 0
    finally:
        shutil.rmtree(build, ignore_errors=True)


def test_run_vehicle_without_its_address_says_what_to_set(monkeypatch, capsys):
    try:
        assert generate_run(monkeypatch, "macrura") != 0
        assert ("--set platform.macrura.subsystem.main.component.frontseat.huxley_address="
                in capsys.readouterr().err)
    finally:
        shutil.rmtree(ROOT / "mit" / "missions" / "build" / INSTANCE, ignore_errors=True)
