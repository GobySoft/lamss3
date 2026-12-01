# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Environment data is fetched from the bucket (here a file:// stand-in) once, into the cache, and
templates get its local path through the ocean_data filter."""

import jinja2
import pytest

from lamss.mission import MissionError, oceandata
from lamss.mission.render import FILTERS


@pytest.fixture
def bucket(tmp_path, monkeypatch):
    remote = tmp_path / "bucket"
    (remote / "atlantic/mass_bay/hycom").mkdir(parents=True)
    (remote / "atlantic/mass_bay/hycom/ts.nc").write_bytes(b"netcdf bytes")
    monkeypatch.setenv("LAMSS_DATA_URL", remote.as_uri())
    monkeypatch.setenv("LAMSS_DATA_CACHE", str(tmp_path / "cache"))
    return remote


def test_fetches_once_into_the_cache(bucket, tmp_path):
    local = oceandata.fetch("atlantic/mass_bay/hycom/ts.nc")
    assert local == tmp_path / "cache/atlantic/mass_bay/hycom/ts.nc"
    assert local.read_bytes() == b"netcdf bytes"
    (bucket / "atlantic/mass_bay/hycom/ts.nc").unlink()
    assert oceandata.fetch("atlantic/mass_bay/hycom/ts.nc") == local


def test_missing_file_leaves_no_partial_download(bucket, tmp_path):
    with pytest.raises(MissionError, match="cannot fetch"):
        oceandata.fetch("atlantic/mass_bay/hycom/missing.nc")
    assert not list((tmp_path / "cache").rglob("*.part"))


@pytest.mark.parametrize("path", ["", "/etc/passwd", "atlantic/../../outside.nc"])
def test_rejects_paths_outside_the_bucket(bucket, path):
    with pytest.raises(MissionError, match="not a path"):
        oceandata.fetch(path)


def test_templates_get_the_local_path(bucket, tmp_path):
    env = jinja2.Environment()
    env.filters.update(FILTERS)
    rendered = env.from_string('file = {{ "atlantic/mass_bay/hycom/ts.nc" | ocean_data }}').render()
    assert rendered == f"file = {tmp_path / 'cache/atlantic/mass_bay/hycom/ts.nc'}"


def test_default_cache_is_outside_the_source_tree(monkeypatch, tmp_path):
    monkeypatch.delenv("LAMSS_DATA_CACHE", raising=False)
    monkeypatch.setenv("XDG_CACHE_HOME", str(tmp_path))
    assert oceandata.cache_dir() == tmp_path / "lamss/virtual-ocean"
