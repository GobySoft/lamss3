# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Public data buckets, each file downloaded once into a local cache.

A Store's cache is ${cache_env}, else $XDG_CACHE_HOME/lamss/<cache> (~/.cache/...), outside the
source tree because some files are gigabytes; ${url_env} replaces the bucket's address, for a
mirror or a local copy (a file:// URL)."""

from __future__ import annotations

import hashlib
import os
import shutil
import sys
import urllib.error
import urllib.request
from dataclasses import dataclass
from pathlib import Path, PurePosixPath

CHUNK = 1 << 20


class StoreError(Exception):
    pass


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while chunk := f.read(CHUNK):
            h.update(chunk)
    return h.hexdigest()


@dataclass(frozen=True)
class Store:
    bucket: str
    url: str
    cache: str
    cache_env: str
    url_env: str

    def cache_dir(self) -> Path:
        if os.environ.get(self.cache_env):
            return Path(os.environ[self.cache_env])
        base = os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache"
        return Path(base) / "lamss" / self.cache

    def local(self, path: str) -> Path:
        relative = PurePosixPath(path)
        if not path or relative.is_absolute() or ".." in relative.parts:
            raise StoreError(f"{path!r} is not a path in the {self.bucket} bucket")
        return self.cache_dir() / relative

    def fetch(self, path: str, size: int | None = None, digest: str | None = None,
              refresh: bool = False) -> Path:
        """The local copy of the bucket file `path`, downloaded the first time (or again with
        `refresh`). With `size` and `digest` (SHA-256) a download that doesn't match is refused, and
        a cached copy of the wrong size is fetched again."""
        local = self.local(path)
        if local.is_file() and not refresh and (size is None or local.stat().st_size == size):
            return local
        url = os.environ.get(self.url_env, self.url).rstrip("/") + "/" + path
        local.parent.mkdir(parents=True, exist_ok=True)
        partial = local.with_name(local.name + ".part")
        print(f"lamss: fetching {url} into {local}", file=sys.stderr, flush=True)
        try:
            with urllib.request.urlopen(url, timeout=60) as response, open(partial, "wb") as out:
                shutil.copyfileobj(response, out, CHUNK)
            if size is not None and partial.stat().st_size != size or \
                    digest is not None and sha256(partial) != digest:
                raise StoreError(f"{url} does not match its manifest entry")
        except (urllib.error.URLError, OSError) as e:
            partial.unlink(missing_ok=True)
            raise StoreError(f"cannot fetch {url}: {e}") from None
        except StoreError:
            partial.unlink(missing_ok=True)
            raise
        partial.replace(local)
        return local
