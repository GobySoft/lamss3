# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Upload a verified cruise tree with the AWS CLI. Objects under raw/ are never replaced: one that
is already there with a different SHA-256 stops the upload. manifest.yml goes last."""

from __future__ import annotations

import json
import subprocess
from pathlib import Path

import yaml

from .archive import DataError

BUCKET = "lamss-cruise-data"
BUCKET_URL = "https://lamss-cruise-data.s3.us-east-1.amazonaws.com/"


def _aws(profile: str | None, *args: str, check: bool = True) -> subprocess.CompletedProcess:
    command = ["aws", *(["--profile", profile] if profile else []), *args]
    return subprocess.run(command, capture_output=True, text=True, check=check)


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


def publish(tree: Path, bucket: str = BUCKET, profile: str | None = None, dry_run: bool = False,
            log=print) -> int:
    manifest = yaml.safe_load((tree / "manifest.yml").read_text())
    cruise = manifest["cruise"]
    uploads = [(e["path"], e["sha256"]) for e in manifest["files"]]
    for extra in ("README.md", "manifest.yml"):
        if (tree / extra).is_file():
            uploads.append((extra, None))
    sent = 0
    for relative, sha in uploads:
        key = f"{cruise}/{relative}"
        remote = _remote_sha256(bucket, key, profile)
        if sha is not None and remote == sha:
            log(f"present  {key}")
            continue
        if sha is not None and remote is not None:
            raise DataError(f"{key} is already in the bucket with different contents; raw files are never rewritten")
        log(f"{'would put' if dry_run else 'put'}  {key}")
        if not dry_run:
            args = ["s3", "cp", "--only-show-errors", "--content-type", _content_type(relative),
                    str(tree / relative), f"s3://{bucket}/{key}"]
            if sha is not None:
                args[2:2] = ["--metadata", f"sha256={sha}"]
            result = _aws(profile, *args, check=False)
            if result.returncode != 0:
                raise DataError(f"upload of {key} failed: {result.stderr.strip()}")
        sent += 1
    return sent
