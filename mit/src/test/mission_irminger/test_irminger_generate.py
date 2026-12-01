# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generating the irminger cruise (and its box1 variant) twice gives byte-identical output. The
bathymetry comes from the lamss-virtual-ocean bucket, so the test serves stand-in files from a
temporary directory instead of downloading them."""

import shutil
from pathlib import Path

import pytest

from lamss.mission.cli import main

ROOT = Path(__file__).resolve().parents[4]
INSTANCE = "irminger_generate_check"
BUCKET_FILES = ["atlantic/irminger/etopo1/etopo1_bedrock_box1.nc",
                "atlantic/irminger/etopo1/etopo1_bedrock_box3.nc"]


@pytest.mark.parametrize("variant", [[], ["box1"]], ids=["irminger", "box1"])
def test_generating_irminger_twice_is_byte_identical(monkeypatch, tmp_path, variant):
    bucket = tmp_path / "bucket"
    for key in BUCKET_FILES:
        (bucket / key).parent.mkdir(parents=True, exist_ok=True)
        (bucket / key).write_bytes(b"stand-in")
    monkeypatch.setenv("LAMSS_DATA_URL", bucket.as_uri())
    monkeypatch.setenv("LAMSS_DATA_CACHE", str(tmp_path / "cache"))
    monkeypatch.setenv("LAMSS_ROOT", str(ROOT))
    build = ROOT / "mit" / "missions" / "build" / INSTANCE
    try:
        assert main(["generate", "irminger", *variant, "--instance", INSTANCE]) == 0
        first = {p: p.read_bytes() for p in build.rglob("*") if p.is_file()}
        assert main(["generate", "irminger", *variant, "--instance", INSTANCE]) == 0
        second = {p: p.read_bytes() for p in build.rglob("*") if p.is_file()}
        assert first and first == second
        moos = (build / "macrura" / "frontseat_sim" / "last.moos").read_text()
        box = "box1" if variant else "box3"
        assert f"etopo1_bedrock_{box}.nc" in moos
    finally:
        shutil.rmtree(build, ignore_errors=True)
