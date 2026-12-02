# The displays component

*This page written by Claude*

`displays` ([`gui/missions/component/displays/displays.py`](../../../missions/component/displays/displays.py)) runs the LAMSS Display Center: a web page of Bokeh plots of a mission's MOOS data. It is the lamss-shared Display Center ported as it is, still reading MOOS through `pymoos`, not converted to Goby. The [`mbat` cruise's `displays` variant](../../../../mit/src/doc/missions/mbat.md#display-center) uses it.

On a **topside** (`server: auto`), `lamssDC_server` serves the page and relays plots from the plot servers to it over a websocket; `btr_plot` and `tloss_display` plot the topside's bearing-time record and transmission loss. On any other platform it runs `small_uVis` (the vehicle's track, array and sound speed), `btr_plot` of the beamformer's `BEAM_DATA` and, when the environment's `ocean_model` is an `EEOF` set, `eeof_plot`, which send their plots to the server of the platform's `topside`. The vehicle side is meant for simulation: in a real deployment the vehicle cannot reach the topside's websocket, so platforms list it in `sim_components`.

```sh
lm tb activate mit gui
lm dep install            # apt packages for pymoos and the plots, then Bokeh and websockets from PyPI
lm b
lm m sim mbat displays    # prints `displays: http://localhost:<port>/`
```

## The Python environment

The Display Center needs Bokeh and websockets, which are not packaged for Ubuntu in usable versions, and `pymoos`, which has no PyPI release for Python 3.11 or later:

- `pymoos` is built by the gui toolbox from [`gui/src/thirdparty/python-moos`](../../thirdparty/python-moos/README.md) against apt's libMOOS and `pybind11-dev`, and installed with the lamss Python packages. Without `pybind11-dev` it is not built and the build says so.
- `lamss dependencies install` creates a virtual environment, `$LAMSS_ROOT/build/gui-venv` (or `$LAMSS_DISPLAY_VENV`), on top of apt's numpy, scipy, PyYAML and netCDF4 (for `eeof_plot`), and installs the versions pinned in [`requirements.txt`](../../python/lamss_display/requirements.txt): Bokeh 3.9.2 and websockets 15.0.1. pip is held to apt's numpy, which apt's scipy is built against. It is the gui toolbox's `source` dependency ([`lamss_display_venv.sh`](../../sh/lamss_display_venv.sh)); `lm dep install --apt-only` skips it, and the installed `lamss_display_venv` does the same on its own. It downloads them, so it is not part of `lamss build`; run either again when `requirements.txt` changes.
- `lamssDC_server`, `btr_plot`, `tloss_display`, `small_uVis` and `eeof_plot` are launchers that run the program in that environment. Without it they exit with a message saying to run `lamss_display_venv` (or `lm dep install`), so the mission shows them `FATAL` and everything else runs as usual.

## Parameters

| Parameter | Default | Meaning |
|---|---|---|
| `http_address` | `localhost` | address `lamssDC_server` serves the page and the websocket on; `0.0.0.0` for other computers, which then reach it at the subsystem's `host` |
| `server` | `auto` | run the server and the topside plots (`true`), the vehicle plots (`false`), or the server on topsides only (`auto`) |
| `tloss_directory` | the subsystem's run directory | where `tloss_display` looks for Bellhop's `tloss*.env`/`tloss*.shd` |
| `tloss` | `min_r: 0, max_r: 1000, delta_r: 10, min_depth: 0, max_depth: 300, delta_z: 5, svp_interval: 30, shd_interval: 30` | `tloss_display`'s receiver grid (m) for its `BELLHOP_REQUEST`s, and how often (s) it asks for a sound speed profile and a new field |

| Process | Where | Configuration |
|---|---|---|
| [`lamssDC_server`](../apps/lamssDC_server.md) | topside | [`lamssDC_server.moos.j2`](../../../missions/component/displays/lamssDC_server.moos.j2) |
| [`btr_plot`](../apps/btr_plot.md) | topside (`IN_BTR_DB`), vehicle (`BEAM_DATA`) | [`btr_plot.moos.j2`](../../../missions/component/displays/btr_plot.moos.j2) |
| [`tloss_display`](../apps/tloss_display.md) | topside | [`tloss_display.moos.j2`](../../../missions/component/displays/tloss_display.moos.j2) |
| [`small_uVis`](../apps/small_uVis.md) | vehicle | [`small_uVis.moos.j2`](../../../missions/component/displays/small_uVis.moos.j2) |
| [`eeof_plot`](../apps/eeof_plot.md) | vehicle, when `environment.ocean_model.kind` is `EEOF` | [`eeof_plot.moos.j2`](../../../missions/component/displays/eeof_plot.moos.j2): the set is `ocean_model.eof_file`, fetched from the `lamss-virtual-ocean` bucket |

Each is a plug of the subsystem's MOOS file and connects to its MOOSDB.

- The server takes two ports from the `http` range: `display_center`, for the page, and `display_center_ws`, for the websocket. The page learns the websocket port, Goby Liaison's port (when the subsystem has a [`viewer`](viewer.md)) and the fleet's platforms (the TLoss source and target choices) from `config.js`, which the server writes from its configuration. It serves the BokehJS of the installed Bokeh under `bokeh/`.
- `lm m sim` and `lm m run` print the page's address as `displays:` for the topside.
- A vehicle's plot servers find the server through the platform's `topside` parameter; generating fails when that topside has no `displays`.
- `small_uVis` draws the cruise's `op_box` and `gateway_buoy` when the cruise has them.
- The page shows the topside's TLoss and BTR and the vehicle's uVis with its BTR, and its EEOF plot under AUV, EEOF. With several vehicles their uVis plots share one panel, the last one wins.
- `lamss_gui_display_center` (ctest) checks that the server serves the page and relays a plot server's plots to a web client; it is skipped without the Python environment.
