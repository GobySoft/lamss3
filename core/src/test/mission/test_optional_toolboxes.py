# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""lamss3 must build and run without access to HydroMAN, so nothing outside the hydroman toolbox
may import, link or include from it. Other toolboxes may use it only by component name (mit's
hydroman variant), which fails with a clear error when the toolbox is inactive, unless they
declare `REQUIRES hydroman` themselves (icex), which keeps them inactive without it too."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]

# a Python import of its mission classes, its CMake targets and package, or its headers and protos
REFERENCE = re.compile(r"missions\.component\.hydroman|lamss_hydroman|lamss::hydroman|lamss/hydroman/")
SKIP_DIRS = {".git", "build", "hydroman", "__pycache__", "run", "log"}


def requires_hydroman(toolbox: Path) -> bool:
    cmake = toolbox / "CMakeLists.txt"
    match = re.search(r"lamss_toolbox\s*\(([^)]*)\)", cmake.read_text()) if cmake.is_file() else None
    words = match.group(1).split() if match else []
    return "REQUIRES" in words and "hydroman" in words[words.index("REQUIRES"):]
SKIP_SUFFIXES = {".md", ".txt"}


def files():
    for path in ROOT.rglob("*"):
        rel = path.relative_to(ROOT)
        if set(rel.parts[:-1]) & SKIP_DIRS or rel.parts[0] == "hydroman" or not path.is_file() \
                or path == Path(__file__).resolve() or requires_hydroman(ROOT / rel.parts[0]):
            continue
        if path.suffix in SKIP_SUFFIXES and path.name != "CMakeLists.txt":
            continue
        yield rel, path


def test_nothing_outside_hydroman_refers_into_it():
    found = []
    for rel, path in files():
        try:
            text = path.read_text()
        except (UnicodeDecodeError, OSError):
            continue
        found += [f"{rel}:{n}" for n, line in enumerate(text.splitlines(), 1) if REFERENCE.search(line)]
    assert not found, "outside hydroman/: " + ", ".join(found)
