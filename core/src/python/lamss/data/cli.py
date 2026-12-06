# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""`lamss data scrub|verify|publish`: put a cruise's logs in the lamss-cruise-data bucket.

scrub writes a new tree from the originals, verify must report nothing, publish uploads it."""

import argparse
import sys
from pathlib import Path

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


def main(argv=None):
    parser = argparse.ArgumentParser(prog="lamss data", description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    def scan_options(p):
        p.add_argument("--rules", help="the cruise's scrub.yml (also checks the manifest)")
        p.add_argument("--originals", help="original data directory: credential values found there "
                       "must not appear in the tree")
        p.add_argument("--literals", help="file of strings that must not appear, one per line "
                       "(keep it out of the repository)")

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
