# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Environment data from the lamss-virtual-ocean bucket, downloaded once into a local cache.

Files are named by their bucket path (`<ocean>/<region>/<source>/<file>`). The cache is
$LAMSS_DATA_CACHE, else $XDG_CACHE_HOME/lamss/virtual-ocean (~/.cache/...), outside the source
tree because some files are gigabytes. $LAMSS_DATA_URL replaces the bucket's address."""

from __future__ import annotations

import os
import shutil
import sys
import urllib.error
import urllib.request
from pathlib import Path, PurePosixPath

from .errors import MissionError

BUCKET_URL = "https://lamss-virtual-ocean.s3.ap-southeast-2.amazonaws.com/"


def cache_dir() -> Path:
    if os.environ.get("LAMSS_DATA_CACHE"):
        return Path(os.environ["LAMSS_DATA_CACHE"])
    base = os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache"
    return Path(base) / "lamss" / "virtual-ocean"


def fetch(path: str) -> Path:
    """The local copy of the bucket file `path`, downloading it the first time."""
    relative = PurePosixPath(path)
    if not path or relative.is_absolute() or ".." in relative.parts:
        raise MissionError(f"{path!r} is not a path in the lamss-virtual-ocean bucket")
    local = cache_dir() / relative
    if local.is_file():
        return local
    url = os.environ.get("LAMSS_DATA_URL", BUCKET_URL).rstrip("/") + "/" + str(relative)
    local.parent.mkdir(parents=True, exist_ok=True)
    partial = local.with_name(local.name + ".part")
    print(f"lamss mission: fetching {url} into {local}", file=sys.stderr, flush=True)
    try:
        with urllib.request.urlopen(url, timeout=60) as response, open(partial, "wb") as out:
            shutil.copyfileobj(response, out, 1 << 20)
    except (urllib.error.URLError, OSError) as e:
        partial.unlink(missing_ok=True)
        raise MissionError(f"cannot fetch {url}: {e}") from None
    partial.replace(local)
    return local


def ocean_data_filter(path: str) -> str:
    return str(fetch(path))
