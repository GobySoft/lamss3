# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generating the irminger cruise (and its variants) twice gives byte-identical output, and each box
picks its own bathymetry and EOF set. Both come from the lamss-virtual-ocean bucket, so the test
serves stand-in files from a temporary directory instead of downloading them."""

import shutil
from pathlib import Path

import pytest

from lamss.mission.cli import main
from lamss.mission.workspace import active_toolboxes

ROOT = Path(__file__).resolve().parents[4]
INSTANCE = "irminger_generate_check"
BUCKET_FILES = ["atlantic/irminger/etopo1/etopo1_bedrock_box1.nc",
                "atlantic/irminger/etopo1/etopo1_bedrock_box3.nc",
                "atlantic/irminger/eeof/eeof_irminger_jul2015.nc",
                "atlantic/irminger/eeof/eeof-irminger-box3.nc",
                "atlantic/irminger/eeof/ar7e-neural-net.nc"]
EOF_FILES = {"box1": "eeof/eeof_irminger_jul2015.nc", "overflow": "eeof/ar7e-neural-net.nc"}


@pytest.mark.parametrize("variant", [[], ["box1"], ["overflow"], ["netsim"], ["displays"]],
                         ids=["irminger", "box1", "overflow", "netsim", "displays"])
def test_generating_irminger_twice_is_byte_identical(monkeypatch, tmp_path, variant):
    if "displays" in variant and "gui" not in active_toolboxes(ROOT):
        pytest.skip("the displays variant needs the gui toolbox")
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
        box = "box1" if variant == ["box1"] else "box3"
        assert f"etopo1_bedrock_{box}.nc" in moos
        assert "uSVP_OceanModel" not in moos
        eof_file = tmp_path / "cache" / "atlantic" / "irminger" / EOF_FILES.get(
            variant[0] if variant else "", "eeof/eeof-irminger-box3.nc")
        # uSVP_OceanModel answers uSimPassiveSonar in its own community, as in missions-lamss
        sensor_sim = (build / "macrura" / "sensor_sim" / "last.moos").read_text()
        assert f"etopo1_bedrock_{box}.nc" in sensor_sim
        assert "nc_file_type: EEOF" in sensor_sim
        assert f'eof_file_path: "{eof_file}"' in sensor_sim
        assert "svp_updates: true" in sensor_sim
        main_moos = (build / "macrura" / "main" / "last.moos").read_text()
        if variant == ["displays"]:
            assert f"eof_file = {eof_file}" in main_moos
        else:
            assert "eeof_plot" not in main_moos
        if variant == ["netsim"]:
            net_sim = (build / "pelagia" / "net_sim" / "last.moos").read_text()
            # pelagia holds station at irminger's gateway buoy
            assert "NAME=1,X=-200,Y=-200,DEPTH=5" in net_sim
            assert "mseas_svp_updates: true" in net_sim
            assert f'eof_file_path: "{eof_file}"' in net_sim
    finally:
        shutil.rmtree(build, ignore_errors=True)
