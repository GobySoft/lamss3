# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""compare_tracking pairs the re-run tracker's results with the recorded ones by vehicle and
transmit time, keeping the last of each (a later one from more buoys replaces an earlier one), and
measures how far apart the paired fixes are."""

import pytest

from lamss.mission.replaytest import Entry
from lamss_icex.compare_tracking import REFERENCE, compare, main, parse, report

GROUP = "lamss::goby::pAcommsHandler_multiplex"


def result(tx, dx=None, dy=None, group=GROUP, dest=4, type="lamss.icex.TrackingResult"):
    pos = " ".join(f"{k}: {v}" for k, v in (("dx", dx), ("x_stdev", 5), ("dy", dy)) if v is not None)
    text = (f"vehicle_tx_time: {tx} dest: {dest} vehicle_pos {{ {pos} }} "
            f"hydrohole_pos {{ x: 0 y: 0 }} modem_pos {{ dx: 1400 dy: -400 }}")
    return Entry(group, type, text)


def test_parse_reads_the_vehicle_correction_only():
    fix = parse(result(1796602725.5, 3.25, -1e-05).text)
    assert (fix.dest, fix.tx_time, fix.dx, fix.dy, fix.stdev) == (4, 1796602725.5, 3.25, -1e-05, 5)
    assert not parse(result(1796602725.5).text).has_fix


def test_pairs_the_last_result_of_each_transmission():
    entries = [result(100, 50, 50), result(100, 3, 4), result(130, 1, 1),
               result(100, 0, 0, REFERENCE + GROUP), result(130, 1, 1, REFERENCE + GROUP),
               result(160, 2, 2, REFERENCE + GROUP),
               # the 2020 type name, and a vehicle the reference never had
               result(190, 0, 0, REFERENCE + GROUP, type="lamss.icex.protobuf.TrackingResult"),
               result(190, 0, 0, dest=5), Entry("other", "lamss.icex.TrackingResult", "")]
    c = compare(entries)
    assert sorted(c.distances) == [0.0, 5.0]
    assert len(c.paired) == 2 and c.fix_mismatch == 0
    assert c.unpaired == pytest.approx(3 / 5)
    text = "\n".join(report(c, "x.goby"))
    assert "| transmissions with a result | 3 | 4 |" in text
    assert "| 2.500 | 5.000 | 5.000 |" in text


def test_main_fails_on_its_thresholds(tmp_path, monkeypatch, capsys):
    entries = [result(100, 3, 4), result(100, 0, 0, REFERENCE + GROUP)]
    monkeypatch.setattr("lamss_icex.compare_tracking.read_log", lambda log, libs: entries)
    log = tmp_path / "x.goby"
    log.write_bytes(b"")
    assert main([str(log), "--max-median", "6", "--report", str(tmp_path / "r.md")]) == 0
    assert "| 5.000 |" in (tmp_path / "r.md").read_text()
    assert main([str(log), "--max-median", "1"]) == 1
    assert main([str(log), "--min-pairs", "2"]) == 1
    assert "FAILED: 1 transmissions with a fix on both sides, fewer than 2" in capsys.readouterr().err
