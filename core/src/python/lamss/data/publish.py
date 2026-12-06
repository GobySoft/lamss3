# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Upload a verified cruise tree with the AWS CLI. Objects under raw/ are never replaced: one that
is already there with a different SHA-256 stops the upload. manifest.yml goes last."""

from __future__ import annotations

import json
import random
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import yaml

from .archive import DataError

BUCKET = "lamss-cruise-data"
BUCKET_URL = "https://lamss-cruise-data.s3.us-east-1.amazonaws.com/"


_THROTTLED = ("Rate exceeded", "SlowDown", "Throttling", "(429)", "(503)")


def _aws(profile: str | None, *args: str, check: bool = True) -> subprocess.CompletedProcess:
    command = ["aws", *(["--profile", profile] if profile else []), *args]
    for attempt in range(8):
        result = subprocess.run(command, capture_output=True, text=True)
        if result.returncode == 0 or not any(t in result.stderr for t in _THROTTLED):
            break
        time.sleep(min(60, 2 ** attempt) * (0.5 + random.random()))
    if check and result.returncode != 0:
        raise subprocess.CalledProcessError(result.returncode, command, result.stdout, result.stderr)
    return result


def _remote_sha256(bucket: str, key: str, profile: str | None) -> str | None:
    result = _aws(profile, "s3api", "head-object", "--bucket", bucket, "--key", key, check=False)
    if result.returncode != 0:
        if "Not Found" in result.stderr or "404" in result.stderr:
            return None
        raise DataError(f"head-object {key}: {result.stderr.strip()}")
    return json.loads(result.stdout).get("Metadata", {}).get("sha256", "")


def _content_type(path: str) -> str:
    if path.endswith(".zst"):
        return "application/zstd"
    if path.endswith(".md"):
        return "text/markdown; charset=utf-8"
    if path.endswith(".yml"):
        return "application/yaml"
    return "application/octet-stream"


def _put(tree: Path, bucket: str, cruise: str, relative: str, sha: str | None, profile: str | None,
         dry_run: bool) -> str:
    key = f"{cruise}/{relative}"
    if sha is not None:
        remote = _remote_sha256(bucket, key, profile)
        if remote == sha:
            return f"present  {key}"
        if remote is not None:
            raise DataError(f"{key} is already in the bucket with different contents; raw files are never rewritten")
    if not dry_run:
        args = ["s3", "cp", "--only-show-errors", "--content-type", _content_type(relative),
                str(tree / relative), f"s3://{bucket}/{key}"]
        if sha is not None:
            args[2:2] = ["--metadata", f"sha256={sha}"]
        result = _aws(profile, *args, check=False)
        if result.returncode != 0:
            raise DataError(f"upload of {key} failed: {result.stderr.strip()}")
    return f"{'would put' if dry_run else 'put'}  {key}"


def publish(tree: Path, bucket: str = BUCKET, profile: str | None = None, dry_run: bool = False,
            log=print, jobs: int = 8) -> int:
    manifest = yaml.safe_load((tree / "manifest.yml").read_text())
    cruise = manifest["cruise"]
    data = [(e["path"], e["sha256"]) for e in manifest["files"]]
    sent = 0
    with ThreadPoolExecutor(jobs) as pool:
        for line in pool.map(lambda item: _put(tree, bucket, cruise, *item, profile, dry_run), data):
            log(line)
            sent += not line.startswith("present")
    # README and manifest last, so the manifest never lists a file that is not there yet
    for extra in ("README.md", "manifest.yml"):
        if (tree / extra).is_file():
            log(_put(tree, bucket, cruise, extra, None, profile, dry_run))
            sent += 1
    return sent
