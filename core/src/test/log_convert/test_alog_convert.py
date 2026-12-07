# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""lamss_log_convert on an alog excerpt (data/sea_dragon_excerpt.alog, from sea_dragon's
20200310T232646 session of ICEX 2020) with core's 2019-2020-hybrid rules from the source tree.

The rules carry the MOOS variables a replay's MOOS apps read as lamss.core.MOOSVariable on
lamss::replay::moos, convert NODE_REPORT for the map, and drop the rest, including what the 2020
gateway posted. The output is read
back with the reader of test_log_convert.py.

$LAMSS_LOG_CONVERT is the converter under test."""

import json
import re
import shutil
import subprocess
from collections import Counter
from pathlib import Path

import pytest

from test_log_convert import CONVERTER, data_entries, read_goby

DATA = Path(__file__).parent / "data"
ALOG = DATA / "sea_dragon_excerpt.alog"
RULES = Path(__file__).parents[2] / "lib" / "log_convert" / "rules" / "2019-2020-hybrid.yml"

pytestmark = pytest.mark.skipif(CONVERTER is None, reason="needs lamss_log_convert")

# carried in the excerpt, by key: counted by hand from the excerpt
CARRIED = {"BATHY_Z": 1, "ICEX20_TRACKING_VEHICLE_POS_IN": 1, "LAT_ORIGIN": 1, "LONG_ORIGIN": 1,
           "SVP_RESPONSE": 3, "VEHICLE_NAME": 1}


def run(tmp_path, datum_lon="-142.40474"):
    era = tmp_path / "rules" / "2019-2020-hybrid"
    era.mkdir(parents=True)
    shutil.copy(RULES, era / "core.yml")
    inputs = tmp_path / "in"
    inputs.mkdir()
    for f in DATA.glob("sea_dragon_excerpt.*"):
        shutil.copy(f, inputs / f.name)
    out, summary = tmp_path / "out.goby", tmp_path / "out.json"
    result = subprocess.run(
        [CONVERTER, "--era", "2019-2020-hybrid", "--node", "sea_dragon", "--session", "20200310T232646",
         "--datum-lat", "71.17911", "--datum-lon", datum_lon, "--rules-dir", str(tmp_path / "rules"),
         "--input", str(inputs / ALOG.name), "--output", str(out), "--summary", str(summary)],
        capture_output=True, text=True)
    return result, out, summary


def test_lists_alog_input():
    result = subprocess.run([CONVERTER, "--list-inputs"], capture_output=True, text=True, check=True)
    assert ".alog" in result.stdout.split()


def test_carries_the_listed_variables(tmp_path):
    result, out, summary = run(tmp_path)
    assert result.returncode == 0, result.stderr
    version, entries = read_goby(out)
    assert version >= 3
    written = data_entries(entries)
    assert {(e[1], e[2]) for e in written} == {
        ("lamss::replay::moos", "lamss.core.MOOSVariable"),
        ("lamss::moos::NODE_REPORT", "lamss.core.LegacyNodeReport"),
        ("goby::middleware::frontseat::node_status", "goby.middleware.frontseat.protobuf.NodeStatus")}
    written = [e for e in written if e[1] == "lamss::replay::moos"]
    keys = Counter()
    for _, _, _, _, data in written:
        # field 1, the key: tag 0x0a, a one-byte length
        assert data[0] == 0x0A
        keys[data[2:2 + data[1]].decode()] += 1
    assert keys == CARRIED
    times = [e[3] for e in written]
    assert times == sorted(times)

    s = json.loads(summary.read_text())
    assert s["inputs"][0]["entries"] == 500


def test_drops_what_the_2020_gateway_posted(tmp_path):
    result, out, _ = run(tmp_path)
    assert result.returncode == 0, result.stderr
    assert re.search(rb"^\S+ +VIEW_SEGLIST +goby::moos::Translator::", ALOG.read_bytes(), re.M)
    assert not any(b"VIEW_SEGLIST" in e[4] for e in data_entries(read_goby(out)[1]))


def test_datum_that_disagrees_with_the_moos_file_fails(tmp_path):
    result, out, _ = run(tmp_path, datum_lon="-142.5")
    assert result.returncode != 0
    assert "LongOrigin" in result.stderr
