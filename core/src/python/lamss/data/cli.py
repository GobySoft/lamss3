# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""`lamss data`: the lamss-cruise-data bucket of recorded cruise logs.

list and fetch download from it, and convert turns a session's raw logs into current-format .goby
logs for replay. scrub writes a new tree from the originals, verify must report
nothing, and publish uploads it."""

import argparse
import os
import sys
from collections import defaultdict
from pathlib import Path

from . import convert as converting
from . import fetch as cruise_data
from .archive import DataError, Rules, scrub, secrets_from, verify
from .publish import BUCKET, publish
from .redact import Scanner


def _literals(path):
    if not path:
        return []
    return [line.strip() for line in Path(path).read_bytes().splitlines() if line.strip()]


def _scanner(args, rules):
    literals = _literals(args.literals)
    if args.originals:
        if rules is None:
            raise DataError("--originals needs --rules")
        literals += secrets_from(rules, Path(args.originals))
    return Scanner(literals, rules.allow if rules else [])


def _verify(args, tree, rules):
    findings = verify(tree, _scanner(args, rules), rules)
    for f in findings:
        print(f"{f.path}:{f.line}: {f.rule}", file=sys.stderr)
    print(f"lamss data verify: {len(findings)} finding(s) in {tree}", file=sys.stderr)
    return 1 if findings else 0


def _size(n):
    for unit in ("B", "kB", "MB", "GB"):
        if n < 1000 or unit == "GB":
            return f"{n:.0f} {unit}" if unit == "B" else f"{n:.1f} {unit}"
        n /= 1000


def _list(args):
    if not args.cruise:
        root = os.environ.get("LAMSS_ROOT")
        if not root:
            raise DataError("name a cruise: LAMSS_ROOT is not set, so the known cruises can't be found")
        for name in cruise_data.known_cruises(Path(root)):
            doc = cruise_data.manifest(name)
            size = sum(f["size"] for f in doc["files"])
            print(f"{name:<28} {len(doc['sessions']):>4} sessions {_size(size):>9}  {doc['title']}")
        return 0
    doc = cruise_data.manifest(args.cruise)
    files = defaultdict(list)
    for e in cruise_data.entries(doc):
        files[(e.tier, e.node, e.session)].append(e)
    starts = {(s.get("tier", "raw"), s["node"], s["id"]): s for s in doc["sessions"]}
    print(f"{doc['cruise']}: {doc['title']}")
    for key in sorted(files, key=lambda k: (starts.get(k, {}).get("start", ""), k)):
        tier, node, session = key
        s = starts.get(key, {})
        minutes = f"{s['duration_s'] / 60:.0f} min" if "duration_s" in s else ""
        print(f"  {session}  {node:<18} {tier:<9} {s.get('start', ''):<25} {minutes:>8} "
              f"{len(files[key]):>3} files {_size(sum(e.size for e in files[key])):>9}")
    return 0


def _fetch(args):
    selected = cruise_data.entries(cruise_data.manifest(args.cruise), args.session, args.node, args.tier)
    if not selected:
        raise DataError("nothing in the manifest matches")
    for entry in selected:
        print(cruise_data.fetch(entry, args.decompress))
    print(f"lamss data fetch: {len(selected)} file(s) in {cruise_data.CRUISE_DATA.cache_dir()}",
          file=sys.stderr)
    return 0


def _convert(args):
    root = os.environ.get("LAMSS_ROOT")
    if not root:
        raise DataError("LAMSS_ROOT is not set, so the cruise's rules can't be found (run lamss data)")
    for path in converting.convert(Path(root), args.cruise, args.session, args.node, args.force):
        print(path)
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(prog="lamss data", description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    def scan_options(p):
        p.add_argument("--rules", help="the cruise's scrub.yml (also checks the manifest)")
        p.add_argument("--originals", help="original data directory: credential values found there "
                       "must not appear in the tree")
        p.add_argument("--literals", help="file of strings that must not appear, one per line "
                       "(keep it out of the repository)")

    p = sub.add_parser("list", help="list the known cruises, or one cruise's sessions")
    p.add_argument("cruise", nargs="?")

    p = sub.add_parser("fetch", help="download a cruise's files into the cache and print their paths")
    p.add_argument("cruise")
    p.add_argument("session", nargs="*", help="session IDs (default: all)")
    p.add_argument("--node", action="append", default=[], help="only this node [repeatable]")
    p.add_argument("--tier", action="append", default=[], choices=["raw", "reference"])
    p.add_argument("--decompress", action="store_true", help="also decompress each file beside it")

    p = sub.add_parser("convert", help="convert sessions' raw logs to one current .goby log per node")
    p.add_argument("cruise")
    p.add_argument("session", nargs="+", help="session IDs")
    p.add_argument("--node", action="append", default=[], help="only this node [repeatable]")
    p.add_argument("--force", action="store_true", help="convert again even if already converted")

    p = sub.add_parser("scrub", help="write a scrubbed, compressed tree from the originals")
    p.add_argument("source", help="directory the rules' session paths are relative to")
    p.add_argument("out", help="directory to write <cruise>/ into")
    p.add_argument("--rules", required=True)
    p.add_argument("--level", type=int, default=15, help="zstd level")
    p.add_argument("--add", action="store_true",
                   help="add the files an existing tree's manifest does not list")

    p = sub.add_parser("verify", help="scan a tree for credentials, addresses and account names")
    p.add_argument("tree")
    scan_options(p)

    p = sub.add_parser("publish", help="verify, then upload a tree")
    p.add_argument("tree")
    scan_options(p)
    p.add_argument("--bucket", default=BUCKET)
    p.add_argument("--profile", help="AWS CLI profile")
    p.add_argument("--dry-run", action="store_true")

    args = parser.parse_args(argv)
    try:
        if args.command == "list":
            return _list(args)
        if args.command == "fetch":
            return _fetch(args)
        if args.command == "convert":
            return _convert(args)
        if args.command == "scrub":
            tree = scrub(Rules.load(Path(args.rules)), Path(args.source), Path(args.out), args.level,
                         add=args.add)
            print(f"lamss data scrub: wrote {tree}; next: lamss data verify {tree} "
                  f"--rules {args.rules} --originals {args.source}", file=sys.stderr)
            return 0
        rules = Rules.load(Path(args.rules)) if args.rules else None
        tree = Path(args.tree)
        if _verify(args, tree, rules):
            return 1
        if args.command == "publish":
            sent = publish(tree, args.bucket, args.profile, args.dry_run)
            print(f"lamss data publish: {sent} object(s) {'to send' if args.dry_run else 'sent'}",
                  file=sys.stderr)
        return 0
    except DataError as e:
        print(f"lamss data: {e}", file=sys.stderr)
        return 1
