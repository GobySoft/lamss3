# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a cruise's upload tree from its originals: `<out>/<cruise>/<tier>/<node>/<session>/<file>.zst`
(tier `raw` or `reference`), README.md and manifest.yml. The originals are only read."""

from __future__ import annotations

import fnmatch
import hashlib
import os
import re
import shutil
import subprocess
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass, field
from datetime import datetime, timezone
from pathlib import Path

import yaml

from .redact import Finding, Redactor, Scanner, harvest_secrets

CHUNK = 1 << 20
TIERS = ("raw", "reference")
# credentials sit in configuration and in the configuration echo at the top of each app's log
HARVEST_HEAD = 4 << 20


class DataError(Exception):
    pass


@dataclass
class Session:
    id: str
    node: str
    source: str
    files: list[str]
    tier: str = "raw"


@dataclass
class Rules:
    path: Path
    cruise: str
    title: str
    sessions: list[Session]
    redact: list[tuple[str, str]] = field(default_factory=list)
    allow: list[str] = field(default_factory=list)
    binary: list[str] = field(default_factory=list)

    @staticmethod
    def load(path: Path) -> "Rules":
        doc = yaml.safe_load(Path(path).read_text())
        try:
            sessions = [Session(str(s["id"]), s["node"], s["source"], list(s["files"]),
                                s.get("tier", "raw")) for s in doc["sessions"]]
            redact = [(r["pattern"], r["replacement"]) for r in doc.get("redact", [])]
            rules = Rules(Path(path), doc["cruise"], doc["title"], sessions, redact,
                          list(doc.get("verify", {}).get("allow", [])), list(doc.get("binary", [])))
        except (KeyError, TypeError) as e:
            raise DataError(f"{path}: missing or malformed {e}") from None
        for s in sessions:
            if s.tier not in TIERS:
                raise DataError(f"{path}: session {s.id}: tier must be one of {TIERS}")
        return rules

    def readme(self) -> Path:
        return self.path.with_name("README.md")

    def is_binary(self, name: str) -> bool:
        return any(fnmatch.fnmatch(name, g) for g in self.binary)


def session_files(source_root: Path, session: Session) -> list[Path]:
    """Each `files` entry is a glob relative to the session's source directory; names are flattened."""
    directory = source_root / session.source
    if not directory.is_dir():
        raise DataError(f"{directory} is not a directory")
    files = {}
    for pattern in session.files:
        matches = [p for p in directory.glob(pattern) if p.is_file() and not p.is_symlink()]
        if not matches:
            raise DataError(f"{directory}: nothing matches {pattern}")
        for p in (p for p in matches if p.stat().st_size > 0):
            if p.name in files and files[p.name] != p:
                raise DataError(f"{session.id}: two files are named {p.name}")
            files[p.name] = p
    return sorted(files.values(), key=lambda p: p.name)


def _compress(plain: Path, compressed: Path, level: int):
    subprocess.run(["zstd", "-q", "-f", f"-{level}", "-T1", "--long=27", str(plain), "-o",
                    str(compressed)], check=True)


def _sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while chunk := f.read(CHUNK):
            h.update(chunk)
    return h.hexdigest()


def _alog_span(path: Path) -> dict:
    start, last = None, None
    with open(path, "rb") as f:
        for line in f:
            if start is None and line.startswith(b"%% LOGSTART"):
                start = float(line.split()[2])
            elif line[:1].isdigit():
                last = line.split(None, 1)[0]
    if start is None:
        return {}
    span = {"start": datetime.fromtimestamp(start, timezone.utc).isoformat(timespec="seconds")}
    if last is not None:
        span["duration_s"] = round(float(last), 1)
    return span


def _datum(path: Path) -> dict:
    datum = {}
    with open(path, "rb") as f:
        for line in f:
            m = re.match(rb"\s*(LatOrigin|LongOrigin)\s*=\s*([-0-9.]+)", line)
            if m:
                datum["lat" if m[1] == b"LatOrigin" else "lon"] = float(m[2])
            if len(datum) == 2:
                break
    return datum


def _scrub_file(job):
    original, relative, work, redact, binary, level = job
    plain = work / "plain" / relative
    plain.parent.mkdir(parents=True, exist_ok=True)
    redactor = Redactor(extra=[(re.compile(p.encode()), r.encode()) for p, r in redact])
    if binary:
        shutil.copyfile(original, plain)
    else:
        with open(original, "rb") as f_in, open(plain, "wb") as f_out:
            for line in f_in:
                f_out.write(redactor.line(line))
    info = {}
    if original.suffix == ".alog":
        info = _alog_span(plain)
    elif original.suffix == "._moos":
        info = {"datum": _datum(plain)}
    compressed = work / "tree" / relative.with_name(relative.name + ".zst")
    compressed.parent.mkdir(parents=True, exist_ok=True)
    _compress(plain, compressed, level)
    entry = {"path": str(relative) + ".zst", "size": compressed.stat().st_size,
             "sha256": _sha256(compressed), "uncompressed_size": plain.stat().st_size,
             "uncompressed_sha256": _sha256(plain)}
    if binary:
        entry["copied_unchanged"] = True
    plain.unlink()
    return entry, redactor.counts, info


def _workers() -> int:
    return max(1, min(4, (os.cpu_count() or 2) // 2))


def _session_key(entry: dict) -> tuple:
    return entry["id"], entry["node"], entry.get("tier", "raw"), entry["source"]


def scrub(rules: Rules, source_root: Path, out_root: Path, level: int = 15, log=print,
          workers: int | None = None, add: bool = False) -> Path:
    """Write the cruise's upload tree under `out_root` and return its directory. With `add`, an
    existing tree gains only the files its manifest does not list; the files it has are kept."""
    cruise_dir = out_root / rules.cruise
    previous = None
    if cruise_dir.exists():
        if not add:
            raise DataError(f"{cruise_dir} exists; scrub writes a new tree (or use --add)")
        previous = yaml.safe_load((cruise_dir / "manifest.yml").read_text())
    elif add:
        raise DataError(f"--add needs an existing tree at {cruise_dir}")
    known = {e["path"] for e in previous["files"]} if previous else set()
    work = out_root / f".{rules.cruise}.work"
    shutil.rmtree(work, ignore_errors=True)
    (work / "tree").mkdir(parents=True)

    sessions = {}
    for entry in (previous or {}).get("sessions", []):
        sessions.setdefault(_session_key(entry), entry)
    jobs, owners = [], []
    for session in rules.sessions:
        key = (session.id, session.node, session.tier, Path(session.source).name)
        sessions.setdefault(key, {"id": session.id, "node": session.node, "tier": session.tier,
                                  "source": key[3]})
        for original in session_files(source_root, session):
            relative = Path(session.tier) / session.node / session.id / original.name
            if str(relative) + ".zst" in known:
                continue
            jobs.append((original, relative, work, rules.redact, rules.is_binary(original.name), level))
            owners.append(key)

    files, totals = [], dict((previous or {}).get("redactions", {}))
    with ProcessPoolExecutor(workers or _workers()) as pool:
        for job, owner, (entry, counts, info) in zip(jobs, owners, pool.map(_scrub_file, jobs)):
            log(f"{job[1]}: " + ("copied unchanged" if job[4] else
                                 ", ".join(f"{k} {v}" for k, v in sorted(counts.items())) or "unchanged"))
            files.append(entry)
            for k, v in counts.items():
                totals[k] = totals.get(k, 0) + v
            for k, v in info.items():
                sessions[owner].setdefault(k, v)

    tree = work / "tree"
    if rules.readme().is_file():
        shutil.copyfile(rules.readme(), tree / "README.md")
    manifest = {"cruise": rules.cruise, "title": rules.title, "sessions": list(sessions.values()),
                "files": sorted((previous or {}).get("files", []) + files, key=lambda e: e["path"]),
                "redactions": dict(sorted(totals.items()))}
    (tree / "manifest.yml").write_text(yaml.safe_dump(manifest, sort_keys=False))
    if previous is None:
        tree.rename(cruise_dir)
    else:
        for path in sorted(p for p in tree.rglob("*") if p.is_file() and p.name != "manifest.yml"):
            target = cruise_dir / path.relative_to(tree)
            target.parent.mkdir(parents=True, exist_ok=True)
            path.replace(target)
        (tree / "manifest.yml").replace(cruise_dir / "manifest.yml")
    shutil.rmtree(work)
    return cruise_dir


def _lines(path: Path):
    if path.suffix == ".zst":
        process = subprocess.Popen(["zstd", "-q", "-d", "-c", "--long=27", str(path)],
                                   stdout=subprocess.PIPE)
        yield from process.stdout
        if process.wait() != 0:
            raise DataError(f"{path}: cannot decompress")
    else:
        with open(path, "rb") as f:
            yield from f


def _harvest_file(path: Path) -> set:
    found, read = set(), 0
    with open(path, "rb") as f:
        for line in f:
            found.update(harvest_secrets(line))
            read += len(line)
            if read > HARVEST_HEAD:
                break
    return found


def secrets_from(rules: Rules, source_root: Path) -> list[bytes]:
    """Credential values in the originals' text files; kept in memory only."""
    paths = [p for s in rules.sessions for p in session_files(source_root, s)
             if p.suffix != ".alog" and not rules.is_binary(p.name)]
    found = set()
    with ProcessPoolExecutor(_workers()) as pool:
        for values in pool.map(_harvest_file, paths):
            found |= values
    return sorted(found)


def _scan_file(job):
    path, relative, scanner = job
    return [Finding(relative, number, rule)
            for number, line in enumerate(_lines(path), 1) for rule in scanner.line(line)]


def verify(tree: Path, scanner: Scanner, rules: Rules | None = None, workers: int | None = None) -> list:
    paths = sorted(p for p in tree.rglob("*") if p.is_file())
    jobs = [(p, str(p.relative_to(tree)), scanner) for p in paths]
    findings = []
    with ProcessPoolExecutor(workers or _workers()) as pool:
        for found in pool.map(_scan_file, jobs):
            findings += found
    if rules is not None:
        manifest = yaml.safe_load((tree / "manifest.yml").read_text())
        for entry in manifest["files"]:
            path = tree / entry["path"]
            if not path.is_file() or path.stat().st_size != entry["size"] or _sha256(path) != entry["sha256"]:
                findings.append(Finding(entry["path"], 0, "does not match manifest"))
    return findings
