# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Where the checkout, its active toolboxes and the install prefix are."""

from __future__ import annotations

import os
from pathlib import Path
from typing import Any, Optional

import yaml

from .concept import MODES
from .errors import MissionError
from .params import flatten
from .registry import Toolbox


def find_root(start: Optional[Path] = None) -> Path:
    """LAMSS_ROOT, else the nearest directory above `start` (default: cwd) holding `.lamss/`."""
    env = os.environ.get("LAMSS_ROOT")
    if env:
        root = Path(env)
        if not (root / ".lamss").is_dir():
            raise MissionError(f"LAMSS_ROOT={env} has no .lamss/ directory")
        return root.resolve()
    here = (start or Path.cwd()).resolve()
    for d in (here, *here.parents):
        if (d / ".lamss").is_dir():
            return d
    raise MissionError(f"not inside a lamss3 checkout (no .lamss/ above {here}); set LAMSS_ROOT")


def active_toolboxes(root: Path) -> list[str]:
    names = ["core"]
    listing = root / ".lamss" / "toolboxes"
    if listing.is_file():
        for line in listing.read_text().splitlines():
            line = line.strip()
            if line and not line.startswith("#") and line not in names:
                names.append(line)
    return names


def _node_file(root: Path) -> dict[str, Any]:
    path = root / ".lamss" / "node.yml"
    if not path.is_file():
        return {}
    try:
        data = yaml.safe_load(path.read_text()) or {}
    except yaml.YAMLError as e:
        raise MissionError(f"{path}: {e}") from None
    if not isinstance(data, dict) or set(data) - {"platform", *MODES}:
        raise MissionError(f"{path}: give platform:, and the settings under {', '.join(m + ':' for m in MODES)}")
    if "platform" in data and not isinstance(data["platform"], str):
        raise MissionError(f"{path}: platform: must be one platform's name")
    for mode in MODES:
        if not isinstance(data.get(mode) or {}, dict):
            raise MissionError(f"{path}: {mode}: must be a mapping of keys to values")
    return data


def node_platform(root: Path) -> Optional[str]:
    """The platform this machine runs, from `.lamss/node.yml`."""
    return _node_file(root).get("platform")


def node_settings(root: Path, mode: str) -> dict[str, Any]:
    """This machine's settings for `mode` from `.lamss/node.yml`: the keys `--set` takes, under
    `sim:` and `run:`, either dotted or nested, and under their `platform_settings:` keys relative
    to its `platform:`."""
    data = _node_file(root)
    section = dict(data.get(mode) or {})
    relative = section.pop("platform_settings", None) or {}
    if not isinstance(relative, dict):
        raise MissionError(f"{root / '.lamss' / 'node.yml'}: {mode}.platform_settings must be a mapping")
    if relative and "platform" not in data:
        raise MissionError(f"{root / '.lamss' / 'node.yml'}: {mode}.platform_settings needs platform:")
    out = dict(flatten(section, dotted=True))
    out.update((f"platform.{data['platform']}.{k}", v) for k, v in flatten(relative, dotted=True))
    return out


def toolboxes(root: Path) -> list[Toolbox]:
    return [Toolbox(name, root / name / "missions") for name in active_toolboxes(root)]


def prefix(root: Path) -> Path:
    env = os.environ.get("LAMSS_PREFIX")
    return Path(env) if env else root / "build" / "usr"
