# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""lamss data list|fetch against a file:// stand-in for the bucket: every download is checked
against the manifest, a bad one leaves nothing in the cache, and the manifest is always re-read
so files published later are found."""

import hashlib
import shutil
import subprocess

import pytest
import yaml

from lamss.data import cli
from lamss.data import fetch as cruise_data
from lamss.data.archive import DataError

pytestmark = pytest.mark.skipif(shutil.which("zstd") is None, reason="needs zstd")

CRUISE = "2099-01-test"


def _sha(data):
    return hashlib.sha256(data).hexdigest()


def _publish(bucket, files, sessions):
    """Writes `files` ({bucket path: plain bytes}) compressed, and their manifest."""
    entries = []
    for path, plain in files.items():
        out = bucket / CRUISE / path
        out.parent.mkdir(parents=True, exist_ok=True)
        compressed = subprocess.run(["zstd", "-q", "--long=27", "-c"], input=plain, capture_output=True,
                                    check=True).stdout
        out.write_bytes(compressed)
        entries.append({"path": path, "size": len(compressed), "sha256": _sha(compressed),
                        "uncompressed_size": len(plain), "uncompressed_sha256": _sha(plain)})
    manifest = {"cruise": CRUISE, "title": "A test cruise", "sessions": sessions,
                "files": sorted(entries, key=lambda e: e["path"])}
    (bucket / CRUISE / "manifest.yml").write_text(yaml.safe_dump(manifest))


SESSIONS = [{"id": "20990101T000000", "node": "auv", "start": "2099-01-01T00:00:00+00:00", "duration_s": 600.0},
            {"id": "20990101T000000", "node": "ship", "start": "2099-01-01T00:00:00+00:00", "duration_s": 900.0},
            {"id": "20990101T010000", "node": "auv", "tier": "reference"}]
FILES = {"raw/auv/20990101T000000/auv.alog.zst": b"0.1 NAV_X pNav 12.5\n",
         "raw/ship/20990101T000000/ship.alog.zst": b"0.2 NODE_REPORT pX NAME=auv\n",
         "reference/auv/20990101T010000/fused.txt.zst": b"t,x,y\n"}


@pytest.fixture
def bucket(tmp_path, monkeypatch):
    remote = tmp_path / "bucket"
    _publish(remote, FILES, SESSIONS)
    monkeypatch.setenv("LAMSS_CRUISE_DATA_URL", remote.as_uri())
    monkeypatch.setenv("LAMSS_CRUISE_DATA_CACHE", str(tmp_path / "cache"))
    return remote


def test_selects_by_session_node_and_tier(bucket):
    doc = cruise_data.manifest(CRUISE)
    assert len(cruise_data.entries(doc)) == 3
    assert [e.node for e in cruise_data.entries(doc, ["20990101T000000"])] == ["auv", "ship"]
    assert [e.node for e in cruise_data.entries(doc, nodes=["ship"])] == ["ship"]
    assert [e.session for e in cruise_data.entries(doc, tiers=["reference"])] == ["20990101T010000"]
    with pytest.raises(DataError, match="no session 20990102T000000"):
        cruise_data.entries(doc, ["20990102T000000"])


def test_fetch_decompresses_into_the_cache_layout(bucket, tmp_path):
    entry = cruise_data.entries(cruise_data.manifest(CRUISE), nodes=["auv"], tiers=["raw"])[0]
    plain = cruise_data.fetch(entry, decompress=True)
    assert plain == tmp_path / "cache" / CRUISE / "raw/auv/20990101T000000/auv.alog"
    assert plain.read_bytes() == b"0.1 NAV_X pNav 12.5\n"
    assert plain.with_suffix(".alog.zst").is_file()


def test_download_that_does_not_match_the_manifest_is_refused(bucket, tmp_path):
    entry = cruise_data.entries(cruise_data.manifest(CRUISE), nodes=["auv"], tiers=["raw"])[0]
    original = bucket / CRUISE / entry.path
    original.write_bytes(original.read_bytes()[:-1] + b"\0")
    with pytest.raises(DataError, match="does not match its manifest entry"):
        cruise_data.fetch(entry)
    assert not [p for p in (tmp_path / "cache").rglob("*") if p.is_file() and p.name != "manifest.yml"]


def test_cached_copy_of_the_wrong_size_is_fetched_again(bucket):
    entry = cruise_data.entries(cruise_data.manifest(CRUISE), nodes=["ship"])[0]
    local = cruise_data.fetch(entry)
    local.write_bytes(b"truncated")
    assert cruise_data.fetch(entry).read_bytes() == (bucket / CRUISE / entry.path).read_bytes()


def test_manifest_is_reread_and_falls_back_to_the_cache_offline(bucket, monkeypatch):
    assert len(cruise_data.entries(cruise_data.manifest(CRUISE))) == 3
    _publish(bucket, {**FILES, "raw/auv/20990101T000000/auv.ylog.zst": b"ylog\n"}, SESSIONS)
    assert len(cruise_data.entries(cruise_data.manifest(CRUISE))) == 4
    monkeypatch.setenv("LAMSS_CRUISE_DATA_URL", (bucket / "gone").as_uri())
    assert len(cruise_data.entries(cruise_data.manifest(CRUISE))) == 4


def test_unknown_cruise_is_an_error(bucket):
    with pytest.raises(DataError, match="cannot fetch"):
        cruise_data.manifest("1999-01-none")


def test_known_cruises_come_from_the_rules_in_the_tree(tmp_path):
    for rules in ["mit/cruise-data/2016-02-a", "icex/cruise-data/2020-03-b", "mit/cruise-data/notes"]:
        (tmp_path / rules).mkdir(parents=True)
    (tmp_path / "mit/cruise-data/2016-02-a/scrub.yml").write_text("{}")
    (tmp_path / "icex/cruise-data/2020-03-b/scrub.yml").write_text("{}")
    assert cruise_data.known_cruises(tmp_path) == ["2016-02-a", "2020-03-b"]


def test_cli_lists_sessions_and_prints_fetched_paths(bucket, tmp_path, capsys):
    assert cli.main(["list", CRUISE]) == 0
    listing = capsys.readouterr().out
    assert "20990101T000000  auv" in listing and "10 min" in listing and "reference" in listing
    assert cli.main(["fetch", CRUISE, "20990101T000000", "--node", "ship", "--decompress"]) == 0
    assert capsys.readouterr().out.split() == [
        str(tmp_path / "cache" / CRUISE / "raw/ship/20990101T000000/ship.alog")]
    assert cli.main(["fetch", CRUISE, "--node", "nobody"]) == 1
