# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""uSVP_OceanModel: sound speed profiles along a path (SVP_REQUEST, answered by SVP_RESPONSE) from
the environment's `ocean_model`, with the depth along the path from iNoaaBathy (`bathymetry`, in the
same subsystem). `ocean_model.kind` picks the model and the key of its file in the
lamss-virtual-ocean bucket (MODEL_FILES); below the model's depths the profile follows the
environment's linear `sound_speed`. uSimPassiveSonar and uSimModemNetwork in the same subsystem
ask for profiles every `request.interval` seconds."""

from lamss.mission import Component, MissionError

from missions.component.bathymetry import Bathymetry
from missions.component.interprocess import Interprocess

# kind: (uSVP_OceanModel field, ocean_model key of its bucket file)
MODEL_FILES = {"EEOF": ("eof_file_path", "eof_file"), "HYCOM": ("hycom_ts_file", "ts_file")}


class SvpOceanModel(Component):
    requires = [Interprocess, Bathymetry]
    sim_only = True
    # internal_wave (EEOF only) is off while its period is null; eofs: [{num, factor}]
    # request: what uSimPassiveSonar and uSimModemNetwork in this subsystem ask for (s, m, m)
    params = {"request": {"interval": 25, "range_resolution": 250, "depth_resolution": 20},
              "profile_samples": 11,
              "depth_sampling": [{"max_depth": 100, "sampling": 2}, {"max_depth": 500, "sampling": 10},
                                 {"max_depth": 6000, "sampling": 50}],
              "internal_wave": {"period": None, "wavelength": None, "heading": None, "eofs": []}}
    plugs = ["uSVP_OceanModel.moos.j2"]

    def derived(self):
        environment = self.platform.parent.parent.resolved_environment
        model = environment.params.get("ocean_model") if environment else None
        kind = model.get("kind") if model else None
        if kind not in MODEL_FILES:
            raise MissionError(f"{self.path}: environment.ocean_model.kind must be one of "
                               f"{sorted(MODEL_FILES)}, not {kind!r}")
        field, key = MODEL_FILES[kind]
        if not model.get(key):
            raise MissionError(f"{self.path}: environment.ocean_model sets no {key} for {kind}")
        if self.params["internal_wave"]["period"] is not None and kind != "EEOF":
            raise MissionError(f"{self.path}: internal_wave needs an EEOF ocean_model, not {kind}")
        return {"model_field": field, "model_file": model[key]}
