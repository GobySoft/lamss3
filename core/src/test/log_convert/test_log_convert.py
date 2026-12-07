# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""lamss_log_convert on a version 2 .goby log cut from a real topside session.

data/ holds the first 600 entries of sea_dragon's 20200310T232646 session of ICEX 2020 (cut at an
entry boundary, with every protobuf descriptor they need) and its goby_logger text log up to the
600th entry's line. Each test converts it with rules written here and reads the output back with a
reader independent of the converter: entries must keep their recorded order, carry the index's
times, and be renamed or dropped as the rules say. When goby_log_tool is installed it must decode
the output too.

$LAMSS_LOG_CONVERT is the converter under test."""

import json
import os
import re
import shutil
import struct
import subprocess
import textwrap
from datetime import datetime, timezone
from pathlib import Path

import pytest

DATA = Path(__file__).parent / "data"
LOG = DATA / "sea_dragon_20200310T232646.goby"
INDEX = DATA / "goby_logger_20200310T232646.txt"
CONVERTER = os.environ.get("LAMSS_LOG_CONVERT") or shutil.which("lamss_log_convert")
GOBY_LOG_TOOL = shutil.which("goby_log_tool")

pytestmark = pytest.mark.skipif(CONVERTER is None, reason="needs lamss_log_convert")

RULES = """
era: test
rules:
  - match: {group_regex: '^goby::health::.*'}
    drop: true
  - match: {scheme: PROTOBUF, type: lamss.protobuf.LegacyNodeReport, group: lamss::moos::NODE_REPORT::out}
    type: lamss.core.LegacyNodeReport
    group: lamss::replay::reference::NODE_REPORT::out
  - match: {type_regex: '^lamss\\.protobuf\\.(LegacyNodeReport|NamedModemRaw)$'}
    type: 'lamss.core.\\1'
default: {goby: keep, moos: drop}
"""


def index_lines(path=INDEX):
    """(time, scheme, type, group, size) of each entry line, as goby_logger wrote them."""
    pattern = re.compile(r"^\[ (\S+ \S+) \]: D: Received (\d+) bytes to log to \[scheme, type, group\] = "
                         r"\[(-?\d+), ([^,]*), (.*)\]$")
    out = []
    for line in path.read_text().splitlines():
        if m := pattern.match(line):
            t = datetime.strptime(m[1], "%Y-%b-%d %H:%M:%S.%f").replace(tzinfo=timezone.utc)
            out.append((t, int(m[3]), m[4], m[5], int(m[2])))
    return out


def read_goby(path):
    """(version, [(scheme, group, type, time or None, data)]) of a .goby log; file descriptors are
    returned as entries too."""
    b = Path(path).read_bytes()
    version = struct.unpack(">I", b[:4])[0]
    pos, groups, types, entries = 4, {}, {}, []
    while pos < len(b):
        assert b[pos:pos + 4] == b"GBY3"
        size = struct.unpack(">I", b[pos + 4:pos + 8])[0]
        scheme, g, t = struct.unpack(">HHH", b[pos + 8:pos + 14])
        p, time = pos + 14, None
        if version >= 3:
            us = struct.unpack(">Q", b[p:p + 8])[0]
            time = datetime.fromtimestamp(us // 1000000, timezone.utc).replace(microsecond=us % 1000000)
            p += 8
        data = b[p:pos + 8 + size - 4]
        pos += 8 + size
        if scheme == 0xFFFF:
            groups[(struct.unpack(">H", data[:2])[0], g)] = data[2:].decode()
        elif scheme == 0xFFFE:
            types[(struct.unpack(">H", data[:2])[0], t)] = data[2:].decode()
        else:
            entries.append((scheme, groups[(scheme, g)], types[(scheme, t)], time, data))
    return version, entries


def data_entries(entries):
    return [e for e in entries if e[1] != "goby::log::ProtobufFileDescriptor"]


def run(tmp_path, rules=RULES, inputs=None, extra=()):
    era = tmp_path / "rules" / "test"
    era.mkdir(parents=True, exist_ok=True)
    (era / "core.yml").write_text(textwrap.dedent(rules))
    out, summary = tmp_path / "out.goby", tmp_path / "out.json"
    args = [CONVERTER, "--era", "test", "--node", "sea_dragon", "--session", "20200310T232646",
            "--datum-lat", "71.17911", "--datum-lon", "-142.40474", "--start", "2020-03-10T23:26:49+00:00",
            "--rules-dir", str(tmp_path / "rules"), "--output", str(out), "--summary", str(summary)]
    for i in inputs if inputs is not None else [("--input", LOG), ("--index", INDEX)]:
        args += [i[0], str(i[1])]
    result = subprocess.run(args + list(extra), capture_output=True, text=True)
    return result, out, summary


def test_converts_with_index_times_renames_and_drops(tmp_path):
    result, out, summary = run(tmp_path)
    assert result.returncode == 0, result.stderr

    recorded = index_lines()
    assert len(recorded) == 600
    kept = [r for r in recorded if not r[3].startswith("goby::health::")]
    version, entries = read_goby(out)
    assert version == 3
    written = data_entries(entries)
    assert len(written) == len(kept) == 577

    for (t, scheme, rtype, group, size), (wscheme, wgroup, wtype, wtime, data) in zip(kept, written):
        assert wtime == t
        assert wscheme == scheme and len(data) == size
        if rtype == "lamss.protobuf.LegacyNodeReport" and group == "lamss::moos::NODE_REPORT::out":
            assert (wtype, wgroup) == ("lamss.core.LegacyNodeReport", "lamss::replay::reference::NODE_REPORT::out")
        elif rtype in ("lamss.protobuf.LegacyNodeReport", "lamss.protobuf.NamedModemRaw"):
            assert (wtype, wgroup) == (rtype.replace("lamss.protobuf.", "lamss.core."), group)
        else:
            assert (wtype, wgroup) == (rtype, group)
    assert written[-1][3] == datetime(2020, 3, 10, 23, 27, 11, 104068, timezone.utc)

    s = json.loads(summary.read_text())
    assert s["totals"] == {"in": 600, "out": 577, "dropped": 23, "renamed": sum(
        1 for r in recorded if r[2] in ("lamss.protobuf.LegacyNodeReport", "lamss.protobuf.NamedModemRaw")),
        "converted": 0, "failures": 0}
    assert s["inputs"] == [{"path": str(LOG), "index": str(INDEX), "entries": 600}]
    assert s["start"] == "2020-03-10T23:26:49.000000Z"
    assert s["first"] == "2020-03-10T23:26:47.419402Z" and s["last"] == "2020-03-10T23:27:11.104068Z"
    dropped = {(d["group"], d["type"]): d["count"] for d in s["dropped"]}
    assert set(g for g, _ in dropped) == {"goby::health::request", "goby::health::response", "goby::health::report"}
    assert sum(dropped.values()) == 23
    assert s["undescribed_types"] == []


def wire_fields(b):
    """(field number, value) of each varint or length-delimited field of a serialized message."""
    pos, out = 0, []

    def varint():
        nonlocal pos
        v = shift = 0
        while True:
            c = b[pos]
            pos += 1
            v |= (c & 0x7F) << shift
            shift += 7
            if c < 0x80:
                return v

    while pos < len(b):
        key = varint()
        number, wire = key >> 3, key & 7
        if wire == 0:
            out.append((number, varint()))
        elif wire == 2:
            n = varint()
            out.append((number, b[pos:pos + n]))
            pos += n
        elif wire in (1, 5):
            pos += 8 if wire == 1 else 4
        else:
            raise ValueError(f"wire type {wire}")
    return out


def described_messages(file_descriptor):
    """Top-level message full names of a serialized FileDescriptorProto (package 2, message_type 4,
    DescriptorProto.name 1)."""
    fields = wire_fields(file_descriptor)
    package = next((v.decode() for n, v in fields if n == 2), "")
    names = [next(v.decode() for n2, v in wire_fields(m) if n2 == 1) for n, m in fields if n == 4]
    return {f"{package}.{name}" if package else name for name in names}


def test_descriptors_precede_each_type(tmp_path):
    result, out, _ = run(tmp_path)
    assert result.returncode == 0, result.stderr
    described = set()
    for scheme, group, type_, _, data in read_goby(out)[1]:
        if group == "goby::log::ProtobufFileDescriptor":
            described |= described_messages(data)
        else:
            assert type_ in described, f"{type_} written before its descriptor"


@pytest.mark.skipif(GOBY_LOG_TOOL is None, reason="needs goby_log_tool")
def test_goby_log_tool_decodes_the_output(tmp_path):
    result, out, _ = run(tmp_path)
    assert result.returncode == 0, result.stderr
    text = tmp_path / "out.txt"
    tool = subprocess.run([GOBY_LOG_TOOL, "--input_file", str(out), "--output_file", str(text),
                           "--format", "DEBUG_TEXT"], capture_output=True, text=True)
    assert tool.returncode == 0, tool.stderr
    lines = text.read_text().splitlines()
    assert len(lines) == 577
    assert not [l for l in lines if "Failed" in l or "_unknown" in l]
    report = [l for l in lines if "lamss.core.LegacyNodeReport" in l]
    assert report and all(" | 2020-Mar-10 23:2" in l for l in report)
    assert any(l.startswith("1 | lamss::replay::reference::NODE_REPORT::out | lamss.core.LegacyNodeReport") for l in lines)


def test_version_3_input_passes_through(tmp_path):
    first, out, _ = run(tmp_path)
    assert first.returncode == 0, first.stderr
    again = tmp_path / "again"
    again.mkdir()
    shutil.copy(out, again / "in.goby")
    result, out2, summary = run(again, rules="era: test\n", inputs=[("--input", again / "in.goby")])
    assert result.returncode == 0, result.stderr
    assert json.loads(summary.read_text())["totals"]["out"] == 577
    before = [e[:4] + (e[4],) for e in data_entries(read_goby(out)[1])]
    after = [e[:4] + (e[4],) for e in data_entries(read_goby(out2)[1])]
    assert before == after


def test_index_is_only_for_version_2(tmp_path):
    first, out, _ = run(tmp_path)
    again = tmp_path / "again"
    again.mkdir()
    shutil.copy(out, again / "in.goby")
    result, _, _ = run(again, inputs=[("--input", again / "in.goby"), ("--index", INDEX)])
    assert result.returncode == 1 and "only for version 2" in result.stderr


@pytest.mark.parametrize("change, message", [
    (lambda lines, i: lines.pop(i), r"entry 599 .* has no line in"),
    (lambda lines, i: lines.insert(i + 1, lines[i]), r"has 600 entries but .* has more index lines"),
    (lambda lines, i: lines.__setitem__(i, lines[i].replace("lamss.protobuf.NamedModemRaw", "lamss.protobuf.LegacyNodeReport", 1)),
     r"entry \d+ \(byte \d+\) of .* is \[1, lamss.protobuf.NamedModemRaw, .*\] but .*:\d+ is \[1, lamss.protobuf.LegacyNodeReport"),
])
def test_index_that_does_not_pair_fails(tmp_path, change, message):
    lines = INDEX.read_text().splitlines(keepends=True)
    entry_lines = [i for i, l in enumerate(lines) if "bytes to log to" in l]
    target = entry_lines[-1] if "has no line" in message or "more index" in message else \
        next(i for i in entry_lines if "NamedModemRaw" in lines[i])
    change(lines, target)
    index = tmp_path / "goby_logger.txt"
    index.write_text("".join(lines))
    result, out, _ = run(tmp_path, inputs=[("--input", LOG), ("--index", index)])
    assert result.returncode == 1
    assert re.search(message, result.stderr), result.stderr
    assert not out.exists()


def test_version_2_without_index_fails(tmp_path):
    result, _, _ = run(tmp_path, inputs=[("--input", LOG)])
    assert result.returncode == 1 and "needs its goby_logger text log" in result.stderr


def test_rename_to_a_type_with_other_fields_fails_with_the_differences(tmp_path):
    rules = """
    era: test
    rules:
      - match: {group_regex: '^goby::health::.*'}
        drop: true
      - match: {type: lamss.protobuf.LegacyNodeReport}
        type: lamss.core.NamedModemRaw
    """
    result, out, _ = run(tmp_path, rules=rules)
    assert result.returncode == 1
    assert "lamss.protobuf.LegacyNodeReport -> lamss.core.NamedModemRaw" in result.stderr
    assert "would not parse as today's type" in result.stderr
    assert re.search(r"\n  lamss\.core\.NamedModemRaw\.\w+ \(\d+\): ", result.stderr)
    assert not out.exists()


def test_kept_type_compiled_in_today_with_other_fields_fails(tmp_path):
    # goby.middleware.protobuf.ProcessHealth's thread_id was a string in 2020
    result, out, _ = run(tmp_path, rules="era: test\n")
    assert result.returncode == 1
    assert "goby.middleware.protobuf.ProcessHealth (kept" in result.stderr
    assert "thread_id (2): string is now int32" in result.stderr
    assert not out.exists()


def test_rename_to_a_type_no_library_has_fails(tmp_path):
    rules = """
    era: test
    rules:
      - match: {group_regex: '^goby::health::.*'}
        drop: true
      - match: {type: lamss.protobuf.LegacyNodeReport}
        type: lamss.nowhere.LegacyNodeReport
    """
    result, _, _ = run(tmp_path, rules=rules)
    assert result.returncode == 1 and "is not in any loaded library" in result.stderr


@pytest.mark.parametrize("rules, message", [
    ("era: test\nrules:\n  - match: {type: x}\n    convert: no_such_converter\n", "no_such_converter"),
    ("era: other\n", "era must be 'test'"),
    ("era: test\nrules:\n  - match: {type: x}\n    drop: true\n    type: y\n", "exactly one of"),
    ("era: test\nrules:\n  - match: {colour: x}\n    drop: true\n", "unknown match key 'colour'"),
    ("era: test\nrules:\n  - match: {type_regex: '('}\n    drop: true\n", "bad regular expression"),
    ("era: test\ndefault: {goby: maybe}\n", "default must be keep or drop"),
])
def test_bad_rules_fail_before_converting(tmp_path, rules, message):
    result, out, _ = run(tmp_path, rules=rules)
    assert result.returncode == 1 and message in result.stderr, result.stderr
    assert not out.exists()


def test_default_drop_and_missing_options(tmp_path):
    result, out, summary = run(tmp_path, rules="era: test\ndefault: {goby: drop}\n")
    assert result.returncode == 0, result.stderr
    assert json.loads(summary.read_text())["totals"]["out"] == 0
    assert data_entries(read_goby(out)[1]) == []

    missing = subprocess.run([CONVERTER, "--era", "test"], capture_output=True, text=True)
    assert missing.returncode == 2 and "missing --node --session --datum-lat" in missing.stderr


def test_lists_the_inputs_it_reads():
    result = subprocess.run([CONVERTER, "--list-inputs"], capture_output=True, text=True, check=True)
    assert ".goby" in result.stdout.split()


def test_inputs_of_one_node_are_merged_in_time_order(tmp_path):
    first, out, _ = run(tmp_path)
    assert first.returncode == 0, first.stderr
    merged = tmp_path / "merged"
    merged.mkdir()
    shutil.copy(out, merged / "in.goby")
    result, out2, summary = run(merged, inputs=[("--input", LOG), ("--index", INDEX),
                                                 ("--input", merged / "in.goby")])
    assert result.returncode == 0, result.stderr
    s = json.loads(summary.read_text())
    assert [i["entries"] for i in s["inputs"]] == [600, 577]
    written = data_entries(read_goby(out2)[1])
    assert len(written) == 2 * 577
    times = [e[3] for e in written]
    assert times == sorted(times)
    assert written[0][3] == written[1][3] and written[0][4] == written[1][4]
