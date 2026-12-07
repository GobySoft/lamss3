# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Download cruise logs from the lamss-cruise-data bucket into a local cache, checked against the
cruise's manifest. The cache is $LAMSS_CRUISE_DATA_CACHE, else ~/.cache/lamss/cruise-data, laid out
as the bucket is; $LAMSS_CRUISE_DATA_URL replaces the bucket's address."""

from __future__ import annotations

import subprocess
import sys
from collections.abc import Iterable
from dataclasses import dataclass
from pathlib import Path

import yaml

from ..store import Store, StoreError, sha256
from .archive import DataError

CRUISE_DATA = Store("lamss-cruise-data", "https://lamss-cruise-data.s3.us-east-1.amazonaws.com/",
                    "cruise-data", "LAMSS_CRUISE_DATA_CACHE", "LAMSS_CRUISE_DATA_URL")


@dataclass(frozen=True)
class Entry:
    cruise: str
    path: str
    size: int
    sha256: str
    uncompressed_size: int
    uncompressed_sha256: str

    @property
    def tier(self) -> str:
        return self.path.split("/")[0]

    @property
    def node(self) -> str:
        return self.path.split("/")[1]

    @property
    def session(self) -> str:
        return self.path.split("/")[2]


def known_cruises(root: Path) -> list[str]:
    """Cruises with rules in the source tree at `root` (the bucket refuses listing)."""
    return sorted(p.parent.name for p in root.glob("*/cruise-data/*/scrub.yml"))


def manifest(cruise: str) -> dict:
    """The cruise's manifest, always downloaded again, since publishing can add to it; the cached
    copy is used when the bucket can't be reached."""
    path = f"{cruise}/manifest.yml"
    try:
        local = CRUISE_DATA.fetch(path, refresh=True)
    except StoreError as e:
        local = CRUISE_DATA.local(path)
        if not local.is_file():
            raise DataError(str(e)) from None
        print(f"lamss data: {e}; using the cached manifest", file=sys.stderr)
    return yaml.safe_load(local.read_text())


def entries(doc: dict, sessions: Iterable[str] = (), nodes: Iterable[str] = (),
            tiers: Iterable[str] = ()) -> list[Entry]:
    sessions, nodes, tiers = set(sessions), set(nodes), set(tiers)
    known = {s["id"] for s in doc["sessions"]}
    if unknown := sessions - known:
        raise DataError(f"no session {', '.join(sorted(unknown))} in {doc['cruise']}")
    selected = [Entry(doc["cruise"], f["path"], f["size"], f["sha256"], f["uncompressed_size"],
                      f["uncompressed_sha256"]) for f in doc["files"]]
    return [e for e in selected if (not sessions or e.session in sessions)
            and (not nodes or e.node in nodes) and (not tiers or e.tier in tiers)]


def fetch(entry: Entry, decompress: bool = False) -> Path:
    """The local copy of `entry`; with `decompress`, the decompressed file beside it."""
    try:
        local = CRUISE_DATA.fetch(f"{entry.cruise}/{entry.path}", entry.size, entry.sha256)
    except StoreError as e:
        raise DataError(str(e)) from None
    if not decompress:
        return local
    plain = local.with_suffix("")
    if plain.is_file() and plain.stat().st_size == entry.uncompressed_size:
        return plain
    partial = plain.with_name(plain.name + ".part")
    try:
        subprocess.run(["zstd", "-q", "-d", "-f", "--long=27", str(local), "-o", str(partial)], check=True)
    except FileNotFoundError:
        raise DataError("--decompress needs zstd (lamss dependencies install)") from None
    if sha256(partial) != entry.uncompressed_sha256:
        partial.unlink()
        raise DataError(f"{local} does not decompress to its manifest entry")
    partial.replace(plain)
    return plain
