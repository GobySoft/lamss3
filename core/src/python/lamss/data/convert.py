# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Convert a cruise's raw session logs into one current-format .goby log per node, with
lamss_log_convert: `<cache>/<cruise>/converted/<session>/<node>.goby`, and `<node>.json`, its
summary. The era (which rules apply) is the `convert: era:` of the cruise's scrub.yml."""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

import yaml

from . import fetch as cruise_data
from .archive import DataError


@dataclass
class NodeSession:
    session: str
    node: str
    datum: dict
    start: str
    files: list[cruise_data.Entry] = field(default_factory=list)


def cruise_rules(root: Path, cruise: str) -> Path:
    found = sorted(root.glob(f"*/cruise-data/{cruise}/scrub.yml"))
    if not found:
        raise DataError(f"no {cruise} under {root}/<toolbox>/cruise-data/")
    return found[0]


def era(root: Path, cruise: str) -> str:
    rules = cruise_rules(root, cruise)
    doc = yaml.safe_load(rules.read_text()) or {}
    value = (doc.get("convert") or {}).get("era")
    if not value:
        raise DataError(f"{rules} has no convert: era:, so its logs can't be converted")
    return value


def converter() -> str:
    """$LAMSS_LOG_CONVERT, else the one in $LAMSS_PREFIX, else the one on PATH."""
    if os.environ.get("LAMSS_LOG_CONVERT"):
        return os.environ["LAMSS_LOG_CONVERT"]
    prefix = os.environ.get("LAMSS_PREFIX")
    if prefix and (Path(prefix) / "bin" / "lamss_log_convert").is_file():
        return str(Path(prefix) / "bin" / "lamss_log_convert")
    found = shutil.which("lamss_log_convert")
    if not found:
        raise DataError("lamss_log_convert not found: build and install core (lamss build)")
    return found


def readable_extensions(program: str) -> set[str]:
    out = subprocess.run([program, "--list-inputs"], capture_output=True, text=True)
    if out.returncode != 0:
        raise DataError(f"{program} --list-inputs failed: {out.stderr.strip()}")
    return set(out.stdout.split())


def node_sessions(doc: dict, sessions: list[str], nodes: list[str]) -> list[NodeSession]:
    known = {s["id"] for s in doc["sessions"]}
    if unknown := set(sessions) - known:
        raise DataError(f"no session {', '.join(sorted(unknown))} in {doc['cruise']}")
    selected = []
    for s in doc["sessions"]:
        if s.get("tier", "raw") != "raw" or s["id"] not in sessions or (nodes and s["node"] not in nodes):
            continue
        if "datum" not in s or "start" not in s:
            raise DataError(f"{doc['cruise']} manifest: session {s['id']} of {s['node']} has no datum or start")
        selected.append(NodeSession(s["id"], s["node"], s["datum"], s["start"]))
    if nodes and (missing := set(nodes) - {n.node for n in selected}):
        raise DataError(f"no raw session of {', '.join(sorted(missing))} among {', '.join(sessions)}")
    for e in cruise_data.entries(doc, sessions, nodes, ["raw"]):
        for n in selected:
            if (n.session, n.node) == (e.session, e.node):
                n.files.append(e)
    return selected


def plain_name(entry: cruise_data.Entry) -> str:
    name = entry.path.rsplit("/", 1)[-1]
    return name[:-4] if name.endswith(".zst") else name


def inputs(files: list[cruise_data.Entry], extensions: set[str]) -> tuple[list[tuple[cruise_data.Entry, cruise_data.Entry | None]], list[str]]:
    """The files lamss_log_convert reads, each .goby with its goby_logger index, and the names of
    the files it can't read yet."""
    by_name = {plain_name(e): e for e in files}
    chosen, skipped = [], []
    for name, entry in sorted(by_name.items()):
        suffix = Path(name).suffix
        if suffix not in (".goby", ".alog"):
            continue
        if suffix not in extensions:
            skipped.append(name)
            continue
        index = None
        if suffix == ".goby":
            stamp = re.search(r"_(\d{8}T\d{6})\.goby$", name)
            index = by_name.get(f"goby_logger_{stamp.group(1)}.txt") if stamp else None
        chosen.append((entry, index))
    return chosen, skipped


def decompress(entry: cruise_data.Entry, into: Path) -> Path:
    local = cruise_data.fetch(entry)
    out = into / plain_name(entry)
    try:
        subprocess.run(["zstd", "-q", "-d", "-f", "--long=27", str(local), "-o", str(out)], check=True)
    except FileNotFoundError:
        raise DataError("lamss data convert needs zstd (lamss dependencies install)") from None
    return out


def output_dir(cruise: str, session: str) -> Path:
    return cruise_data.CRUISE_DATA.cache_dir() / cruise / "converted" / session


def convert_node(cruise: str, era_name: str, program: str, ns: NodeSession,
                 extensions: set[str], force: bool) -> Path | None:
    out_dir = output_dir(cruise, ns.session)
    goby, summary = out_dir / f"{ns.node}.goby", out_dir / f"{ns.node}.json"
    if not force and goby.is_file() and summary.is_file():
        print(f"lamss data convert: {goby} is already converted (--force converts again)", file=sys.stderr)
        return goby
    chosen, skipped = inputs(ns.files, extensions)
    for name in skipped:
        print(f"lamss data convert: {ns.node} {ns.session}: {program} can't read {name} yet; left out",
              file=sys.stderr)
    if not chosen:
        print(f"lamss data convert: {ns.node} {ns.session}: nothing to convert", file=sys.stderr)
        return None
    out_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=f"lamss-convert-{ns.node}-") as tmp:
        args = [program, "--era", era_name, "--node", ns.node, "--session", ns.session,
                "--datum-lat", str(ns.datum["lat"]), "--datum-lon", str(ns.datum["lon"]),
                "--start", ns.start]
        for entry, index in chosen:
            args += ["--input", str(decompress(entry, Path(tmp)))]
            if index:
                args += ["--index", str(decompress(index, Path(tmp)))]
        args += ["--output", str(goby), "--summary", str(summary)]
        if subprocess.run(args).returncode != 0:
            goby.unlink(missing_ok=True)
            summary.unlink(missing_ok=True)
            raise DataError(f"{ns.node} {ns.session}: lamss_log_convert failed")
    return goby


def convert(root: Path, cruise: str, sessions: list[str], nodes: list[str], force: bool) -> list[Path]:
    era_name = era(root, cruise)
    program = converter()
    extensions = readable_extensions(program)
    selected = node_sessions(cruise_data.manifest(cruise), sessions, nodes)
    written = [p for ns in selected if (p := convert_node(cruise, era_name, program, ns, extensions, force))]
    if not written:
        raise DataError("nothing was converted")
    return written
