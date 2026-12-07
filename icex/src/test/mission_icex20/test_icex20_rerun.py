# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""`lamss mission replay icex20 <session> --rerun tracker,optimizer` on stand-in converted logs:
the topside's playback moves the recorded tracker and optimizer outputs to
lamss::replay::reference::<group>, the tracker takes the recorded Micro-Modem receptions and drives
no modem, and the optimizer sends no selection. No recorded data is needed."""

import shutil
import subprocess
from pathlib import Path

import pytest

from lamss.mission.cli import main

ROOT = Path(__file__).resolve().parents[4]
INSTANCE = "icex20_rerun_check"


def test_a_recorded_session_runs_the_tracker_and_optimizer_again(monkeypatch, tmp_path):
    playback = shutil.which("goby_playback")
    if not playback or "group_map" not in subprocess.run([playback, "--example_config"], capture_output=True,
                                                         text=True, timeout=30).stdout:
        pytest.skip("needs a goby_playback with group_map")
    converted = tmp_path / "2020-03-icex20" / "converted"
    for log in (converted / "20200311T184943" / "sea_dragon.goby", converted / "20200311T183227" / "macrura.goby"):
        log.parent.mkdir(parents=True, exist_ok=True)
        log.write_bytes(b"")
    monkeypatch.setenv("LAMSS_ROOT", str(ROOT))
    monkeypatch.setenv("LAMSS_CRUISE_DATA_CACHE", str(tmp_path))
    build = ROOT / "icex" / "missions" / "build" / INSTANCE
    try:
        assert main(["replay", "icex20", "tethered", "--rerun", "tracker,optimizer", "--generate",
                     "--instance", INSTANCE]) == 0
        main_dir = build / "sea_dragon" / "main"
        playback = (main_dir / "goby_playback.pb.cfg").read_text()
        for group in ("lamss::goby::pAcommsHandler_multiplex", "icex_transmit_change_notification",
                      "icex_tracker_mm_tx", "lamss::icex::optimizer_data", "lamss::objfunc_request"):
            assert f'group_map {{ regex: "^{group}$" format: "lamss::replay::reference::$&" }}' in playback
        assert 'field: "vehicle_tx_time"' in playback
        tracker = (main_dir / "lamss_icex_tracker.pb.cfg").read_text()
        assert "start_modems: false" in tracker and "udp {" not in tracker
        assert tracker.count("driver_type: DRIVER_WHOI_MICROMODEM") == 5
        assert "publish_selection: false" in (main_dir / "lamss_icex_optimizer.pb.cfg").read_text()
        assert "group_map" not in (build / "macrura" / "main" / "goby_playback.pb.cfg").read_text()
    finally:
        shutil.rmtree(build, ignore_errors=True)
