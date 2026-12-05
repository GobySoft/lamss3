# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a cruise's upload tree from its originals: `<out>/<cruise>/raw/<node>/<session>/<file>.zst`,
README.md and manifest.yml. The originals are only read."""

from __future__ import annotations

import fnmatch
import hashlib
import re
import shutil
import subprocess
from dataclasses import dataclass, field
from datetime import datetime, timezone
from pathlib import Path

import yaml

from .redact import Redactor, Scanner, harvest_secrets

CHUNK = 1 << 20


class DataError(Exception):
    pass


@dataclass
class Session:
    id: str
    node: str
    source: str
    files: list[str]


@dataclass
class Rules:
    path: Path
    cruise: str
    title: str
    sessions: list[Session]
    redact: list[tuple[re.Pattern, bytes]] = field(default_factory=list)
    allow: list[str] = field(default_factory=list)

    @staticmethod
    def load(path: Path) -> "Rules":
        doc = yaml.safe_load(Path(path).read_text())
        try:
            sessions = [Session(str(s["id"]), s["node"], s["source"], list(s["files"]))
                        for s in doc["sessions"]]
            redact = [(re.compile(r["pattern"].encode()), r["replacement"].encode())
                      for r in doc.get("redact", [])]
            return Rules(Path(path), doc["cruise"], doc["title"], sessions, redact,
                         list(doc.get("verify", {}).get("allow", [])))
        except (KeyError, TypeError) as e:
            raise DataError(f"{path}: missing or malformed {e}") from None

    def readme(self) -> Path:
        return self.path.with_name("README.md")


def _session_files(source_root: Path, session: Session) -> list[Path]:
    directory = source_root / session.source
    if not directory.is_dir():
        raise DataError(f"{directory} is not a directory")
    files = sorted(p for p in directory.iterdir()
                   if p.is_file() and not p.is_symlink() and p.stat().st_size > 0
                   and any(fnmatch.fnmatch(p.name, g) for g in session.files))
    if not files:
        raise DataError(f"{directory}: nothing matches {session.files}")
    return files


def _compress(plain: Path, compressed: Path, level: int):
    subprocess.run(["zstd", "-q", "-f", f"-{level}", "-T2", "--long=27", str(plain), "-o",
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


def scrub(rules: Rules, source_root: Path, out_root: Path, level: int = 15, log=print) -> Path:
    """Write the cruise's upload tree under `out_root` and return its directory."""
    cruise_dir = out_root / rules.cruise
    if cruise_dir.exists():
        raise DataError(f"{cruise_dir} exists; scrub writes a new tree")
    work = out_root / f".{rules.cruise}.work"
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)

    redactor = Redactor(extra=rules.redact)
    manifest = {"cruise": rules.cruise, "title": rules.title, "sessions": [], "files": []}
    for session in rules.sessions:
        entry = {"id": session.id, "node": session.node, "source": Path(session.source).name}
        for original in _session_files(source_root, session):
            relative = Path("raw") / session.node / session.id / original.name
            plain = work / relative
            plain.parent.mkdir(parents=True, exist_ok=True)
            before = dict(redactor.counts)
            with open(original, "rb") as f_in, open(plain, "wb") as f_out:
                for line in f_in:
                    f_out.write(redactor.line(line))
            changed = {k: v - before.get(k, 0) for k, v in redactor.counts.items()
                       if v != before.get(k, 0)}
            log(f"{relative}: " + (", ".join(f"{k} {v}" for k, v in sorted(changed.items()))
                                    or "unchanged"))
            if original.suffix == ".alog":
                entry.update(_alog_span(plain))
            elif original.suffix == "._moos":
                entry.setdefault("datum", _datum(plain))
            compressed = work / "tree" / relative.with_name(relative.name + ".zst")
            compressed.parent.mkdir(parents=True, exist_ok=True)
            _compress(plain, compressed, level)
            manifest["files"].append({
                "path": str(relative) + ".zst", "size": compressed.stat().st_size,
                "sha256": _sha256(compressed), "uncompressed_size": plain.stat().st_size,
                "uncompressed_sha256": _sha256(plain)})
            plain.unlink()
        manifest["sessions"].append(entry)

    tree = work / "tree"
    if rules.readme().is_file():
        shutil.copyfile(rules.readme(), tree / "README.md")
    manifest["redactions"] = dict(sorted(redactor.counts.items()))
    (tree / "manifest.yml").write_text(yaml.safe_dump(manifest, sort_keys=False))
    tree.rename(cruise_dir)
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


def secrets_from(rules: Rules, source_root: Path) -> list[bytes]:
    """Credential values in the originals; kept in memory only."""
    found = set()
    for session in rules.sessions:
        for original in _session_files(source_root, session):
            if original.suffix in (".alog",):
                continue
            for line in _lines(original):
                found.update(harvest_secrets(line))
    return sorted(found)


def verify(tree: Path, scanner: Scanner, rules: Rules | None = None) -> list:
    from .redact import Finding

    findings = []
    for path in sorted(p for p in tree.rglob("*") if p.is_file()):
        relative = str(path.relative_to(tree))
        for number, line in enumerate(_lines(path), 1):
            for rule in scanner.line(line):
                findings.append(Finding(relative, number, rule))
    if rules is not None:
        manifest = yaml.safe_load((tree / "manifest.yml").read_text())
        for entry in manifest["files"]:
            path = tree / entry["path"]
            if not path.is_file() or path.stat().st_size != entry["size"] or _sha256(path) != entry["sha256"]:
                findings.append(Finding(entry["path"], 0, "does not match manifest"))
    return findings
