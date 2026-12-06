# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""lamss data: scrub removes credentials, addresses and account names without touching the data
around them, verify catches what scrub misses, and publish never rewrites a raw file."""

import json
import shutil
import subprocess
import textwrap

import pytest
import yaml

from lamss.data import publish as publish_module
from lamss.data.archive import DataError, Rules, scrub, secrets_from, verify
from lamss.data.redact import Redactor, Scanner

pytestmark = pytest.mark.skipif(shutil.which("zstd") is None, reason="needs zstd")


@pytest.mark.parametrize("original, scrubbed", [
    (b'    mysql_password: "hunter22"\n', b'    mysql_password: "REDACTED"\n'),
    (b'    mysql_user: "someone"\n', b'    mysql_user: "REDACTED"\n'),
    (b'#     crypto_passphrase: "open sesame" \n', b'#     crypto_passphrase: "REDACTED" \n'),
    (b"  DB_PASSWORD = abc def\n", b"  DB_PASSWORD = REDACTED\n"),
    (b'    huxley_tcp_address: "10.1.2.3"\n', b'    huxley_tcp_address: "REDACTED"\n'),
    (b'    udp_host: "boat-pc"\n', b'    udp_host: "REDACTED"\n'),
    (b"ServerHost = localhost\n", b"ServerHost = localhost\n"),
    (b"    tcp_port: 11000\n", b"    tcp_port: 11000\n"),
    (b"1.5  APP_MSG  pX  peer=10.0.0.7:5000 ok\n", b"1.5  APP_MSG  pX  peer=192.0.2.1:5000 ok\n"),
    (b"1.5  APP_MSG  pX  from 127.0.0.1\n", b"1.5  APP_MSG  pX  from 127.0.0.1\n"),
    (b'2.0  IFS_RAW_OUT  iFS  raw: "$BPTMR,1,3,$CAREV:184424:COPROC:0.94.0.43/4D*73"\n',
     b'2.0  IFS_RAW_OUT  iFS  raw: "$BPTMR,1,3,$CAREV:184424:COPROC:0.94.0.43/4D*73"\n'),
    (b"2.0  ACOMMS_NMEA_IN  pA  $CAREV,184424,AUV,0.93.0.52*1B\n",
     b"2.0  ACOMMS_NMEA_IN  pA  $CAREV,184424,AUV,0.93.0.52*1B\n"),
    (b"3.0  NAV_X  pNav  1234.5678\n", b"3.0  NAV_X  pNav  1234.5678\n"),
    (b"t,lat,ipAddress\n1.0,71.2,10.20.30.40\n", b"t,lat,ipAddress\n1.0,71.2,192.0.2.1\n"),
    (b"1.0  APP_MSG  pX  joined group 239.255.7.15\n", b"1.0  APP_MSG  pX  joined group 239.255.7.15\n"),
    (b"dir: /home/alice/logs/run1\n", b"dir: /home/user/logs/run1\n"),
    (b"mail bob.smith@example.org now\n", b"mail user@example.com now\n"),
    (b"Raw Data Filename: C:\\Users\\dave\\xctd\\a.rdf\n", b"Raw Data Filename: C:\\Users\\user\\xctd\\a.rdf\n"),
    (b'4.0  STATUS  pX  @PB[x.Status] db_user: "joe" depth: 3\n',
     b'4.0  STATUS  pX  @PB[x.Status] db_user: "REDACTED" depth: 3\n'),
])
def test_scrub_rules(original, scrubbed):
    assert Redactor().line(original) == scrubbed


@pytest.mark.parametrize("line, rules", [
    (b'mysql_password: "REDACTED"\n', []),
    (b'mysql_password: "x7y8z9"\n', ["credential"]),
    (b"udp_dest: 172.16.4.4\n", ["address"]),
    (b"$CAREV:1:COPROC:0.94.0.43\n", []),
    (b"node at 192.0.2.1\n", []),
    (b"see /home/carol/x\n", ["home directory"]),
    (b"C:\\Users\\erin\\x\n", ["home directory"]),
    (b"-----BEGIN RSA PRIVATE KEY-----\n", ["private key"]),
    (b"key AKIAABCDEFGHIJKLMNOP\n", ["access key id"]),
    (b"\x9a\x01|.A)..}@1.kuL random bytes\n", []),
    (b"write to ops@lab.example.org\n", ["e-mail"]),
    (b"plain words that hide sekritvalue\n", ["literal"]),
])
def test_verify_rules(line, rules):
    assert Scanner(literals=[b"sekritvalue"]).line(line) == rules


@pytest.fixture
def cruise(tmp_path):
    session = tmp_path / "orig/boat/boat_1_1_2020_____00_00_00"
    session.mkdir(parents=True)
    (session / "boat_1_1_2020_____00_00_00.alog").write_bytes(textwrap.dedent("""\
        %% LOGSTART               1577836800.00
        0.5   NAV_X   pNav   12.5
        9.0   APP_MSG pX     peer=10.0.0.7
        """).encode())
    (session / "boat_1_1_2020_____00_00_00._moos").write_bytes(
        b"LatOrigin = 42.5\nLongOrigin = -70.5\n  mysql_password: \"opensesame\"\n")
    (session / "empty.blog").write_bytes(b"")
    (tmp_path / "orig/boat/boat_20200101T000000.goby").write_bytes(b"\x00\x01 peer=10.0.0.9 \xff")
    (tmp_path / "orig/boat/fig.pdf").write_bytes(b"%PDF figure")
    rules_file = tmp_path / "rules/scrub.yml"
    rules_file.parent.mkdir()
    rules_file.write_text(yaml.safe_dump({
        "cruise": "2020-01-test", "title": "Test",
        "sessions": [{"id": "20200101T000000", "node": "boat",
                      "source": "boat/boat_1_1_2020_____00_00_00",
                      "files": ["*.alog", "*._moos", "*.blog"]},
                     {"id": "20200101T000000", "node": "boat", "tier": "reference", "source": "boat",
                      "files": ["fig.pdf"]}],
        "binary": ["*.pdf", "*.goby"]}))
    (rules_file.parent / "README.md").write_text("# Test\n")
    tree = scrub(Rules.load(rules_file), tmp_path / "orig", tmp_path / "out", level=3, log=lambda s: None)
    return tmp_path, Rules.load(rules_file), tree


def test_scrub_writes_a_compressed_tree_and_manifest(cruise):
    tmp_path, rules, tree = cruise
    manifest = yaml.safe_load((tree / "manifest.yml").read_text())
    assert [f["path"] for f in manifest["files"]] == [
        "raw/boat/20200101T000000/boat_1_1_2020_____00_00_00._moos.zst",
        "raw/boat/20200101T000000/boat_1_1_2020_____00_00_00.alog.zst",
        "reference/boat/20200101T000000/fig.pdf.zst"]
    assert manifest["files"][2]["copied_unchanged"]
    assert manifest["sessions"][1] == {"id": "20200101T000000", "node": "boat", "tier": "reference",
                                       "source": "boat"}
    assert manifest["sessions"][:1] == [{
        "id": "20200101T000000", "node": "boat", "tier": "raw", "source": "boat_1_1_2020_____00_00_00",
        "datum": {"lat": 42.5, "lon": -70.5}, "start": "2020-01-01T00:00:00+00:00",
        "duration_s": 9.0}]
    assert manifest["redactions"] == {"address": 1, "credential": 1}
    assert (tree / "README.md").read_text() == "# Test\n"
    alog = subprocess.run(["zstd", "-q", "-d", "-c", "--long=27", str(tree / manifest["files"][1]["path"])],
                          capture_output=True, check=True).stdout
    assert b"12.5" in alog and b"192.0.2.1" in alog and b"10.0.0.7" not in alog
    assert verify(tree, Scanner(secrets_from(rules, tmp_path / "orig")), rules) == []
    with pytest.raises(DataError, match="exists"):
        scrub(rules, tmp_path / "orig", tmp_path / "out", log=lambda s: None)


def test_add_scrubs_only_new_files_and_keeps_the_rest(tmp_path, cruise):
    _, rules, tree = cruise
    before = yaml.safe_load((tree / "manifest.yml").read_text())
    kept = tree / before["files"][0]["path"]
    kept_bytes = kept.read_bytes()
    with pytest.raises(DataError, match="--add"):
        scrub(rules, tmp_path / "orig", tmp_path / "out", log=lambda s: None)
    session = tmp_path / "orig/boat/boat_2_1_2020_____00_00_00"
    session.mkdir()
    (session / "boat_2_1_2020_____00_00_00.alog").write_bytes(b"%% LOGSTART 1577923200.0\n1.0 X p 1\n")
    rules.sessions.append(type(rules.sessions[0])("20200102T000000", "boat", "boat/boat_2_1_2020_____00_00_00",
                                                  ["*.alog"]))
    logged = []
    scrub(rules, tmp_path / "orig", tmp_path / "out", level=3, log=logged.append, add=True)
    after = yaml.safe_load((tree / "manifest.yml").read_text())
    assert logged == ["raw/boat/20200102T000000/boat_2_1_2020_____00_00_00.alog: unchanged"]
    assert kept.read_bytes() == kept_bytes
    assert len(after["files"]) == len(before["files"]) + 1
    assert [s["id"] for s in after["sessions"]] == ["20200101T000000", "20200101T000000", "20200102T000000"]
    assert after["redactions"] == before["redactions"]
    assert verify(tree, Scanner(), rules) == []


def test_loopback_hosts_are_not_secrets():
    from lamss.data.redact import harvest_secrets
    assert harvest_secrets(b'    mysql_host: "127.0.0.1"\n') == []
    assert harvest_secrets(b'    mysql_host: "db.example.org"\n') == [b"db.example.org"]


def test_binary_files_are_copied_unchanged_and_still_scanned(tmp_path, cruise):
    _, rules, tree = cruise
    rules.sessions[1].files.append("*.goby")
    out = tmp_path / "out2"
    tree2 = scrub(rules, tmp_path / "orig", out, level=3, log=lambda s: None)
    goby = tree2 / "reference/boat/20200101T000000/boat_20200101T000000.goby.zst"
    data = subprocess.run(["zstd", "-q", "-d", "-c", "--long=27", str(goby)], capture_output=True,
                          check=True).stdout
    assert data == b"\x00\x01 peer=10.0.0.9 \xff"
    assert {(f.path, f.rule) for f in verify(tree2, Scanner(), rules)} == {
        ("reference/boat/20200101T000000/boat_20200101T000000.goby.zst", "address")}


def test_verify_finds_a_secret_the_rules_missed_and_a_changed_file(cruise):
    tmp_path, rules, tree = cruise
    (tree / "notes.txt").write_bytes(b"remember opensesame\n")
    moos = tree / "raw/boat/20200101T000000/boat_1_1_2020_____00_00_00._moos.zst"
    subprocess.run(["zstd", "-q", "-f", "-o", str(moos), "-"], input=b"changed\n", check=True)
    secrets = secrets_from(rules, tmp_path / "orig")
    assert secrets == [b"opensesame"]
    found = {(f.path, f.rule) for f in verify(tree, Scanner(secrets), rules)}
    assert found == {("notes.txt", "literal"),
                     ("raw/boat/20200101T000000/boat_1_1_2020_____00_00_00._moos.zst",
                      "does not match manifest")}


def test_publish_skips_present_files_and_refuses_to_rewrite(cruise, monkeypatch):
    _, _, tree = cruise
    manifest = yaml.safe_load((tree / "manifest.yml").read_text())
    remote = {f"2020-01-test/{manifest['files'][0]['path']}": manifest["files"][0]["sha256"]}
    sent = []

    def fake_aws(profile, *args, check=True):
        if args[1] == "head-object":
            key = args[args.index("--key") + 1]
            if key in remote:
                out = json.dumps({"Metadata": {"sha256": remote[key]}})
                return subprocess.CompletedProcess(args, 0, out, "")
            return subprocess.CompletedProcess(args, 255, "", "An error occurred (404) Not Found")
        sent.append(args[-1])
        return subprocess.CompletedProcess(args, 0, "", "")

    monkeypatch.setattr(publish_module, "_aws", fake_aws)
    assert publish_module.publish(tree, log=lambda s: None) == 4
    prefix = "s3://lamss-cruise-data/2020-01-test/"
    assert sorted(sent[:2]) == sorted(prefix + manifest["files"][i]["path"] for i in (1, 2))
    assert sent[2:] == [prefix + "README.md", prefix + "manifest.yml"]

    remote[f"2020-01-test/{manifest['files'][1]['path']}"] = "0" * 64
    with pytest.raises(DataError, match="never rewritten"):
        publish_module.publish(tree, log=lambda s: None)
