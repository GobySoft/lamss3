# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Environment data from the lamss-virtual-ocean bucket, downloaded once into a local cache.

Files are named by their bucket path (`<ocean>/<region>/<source>/<file>`). The cache is
$LAMSS_DATA_CACHE, else $XDG_CACHE_HOME/lamss/virtual-ocean (~/.cache/...). $LAMSS_DATA_URL
replaces the bucket's address."""

from __future__ import annotations

from pathlib import Path

from ..store import Store, StoreError
from .errors import MissionError

VIRTUAL_OCEAN = Store("lamss-virtual-ocean", "https://lamss-virtual-ocean.s3.ap-southeast-2.amazonaws.com/",
                      "virtual-ocean", "LAMSS_DATA_CACHE", "LAMSS_DATA_URL")
# recorded cruise logs; `lamss data` downloads and converts them, replay reads the converted ones
CRUISE_DATA = Store("lamss-cruise-data", "https://lamss-cruise-data.s3.us-east-1.amazonaws.com/",
                    "cruise-data", "LAMSS_CRUISE_DATA_CACHE", "LAMSS_CRUISE_DATA_URL")


def cache_dir() -> Path:
    return VIRTUAL_OCEAN.cache_dir()


def fetch(path: str) -> Path:
    """The local copy of the bucket file `path`, downloading it the first time."""
    try:
        return VIRTUAL_OCEAN.fetch(path)
    except StoreError as e:
        raise MissionError(str(e)) from None


def ocean_data_filter(path: str) -> str:
    return str(fetch(path))
