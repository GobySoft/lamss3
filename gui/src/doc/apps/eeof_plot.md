---
title: eeof_plot
toolbox: gui
kind: script
source: gui/src/python/lamss_display/uPlot/
inferred_by: Claude
inferred_from: 043f556
status: inferred
reviewed_by:
reviewed_on:
launched_by: [displays]
---

# eeof_plot

!!! warning "Inferred by Claude"
    Written by Claude from the source at lamss-shared `043f556`, not from a design document or by
    the app's authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

eeof_plot (`uPlot/eeof_plot.py`, class `EEOFPlot`) compares the sound speed a vehicle measures with
an empirical EOF (EEOF) set, the one uSVP_OceanModel's `EEOF` mode reads **[code]**. On the left it
plots the measurements and their trend on the set's depths; on the right the set's baseline
profile, the trend and a least-squares fit of the EOF weights to the trend **[code]**. It sends the
data to [lamssDC_server](lamssDC_server.md), and the page's `plots/eeof.js` draws it under AUV,
EEOF (`plot_auv_eeof1`) **[code]**.

## Interfaces

The tables are written by hand: `lamss docs extract` reads C++ only.

### Subscribes

| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `SOUND_SPEED`, `CTD_SOUND_VELOCITY` | MOOS | double, m/s | `handle_mail` | sound speed at the vehicle **[code]** | placed at the depth of the last `NODE_REPORT` **[code]**; `CTD_SOUND_VELOCITY` (iCTD, uSimCTD, uSimCTD_OceanModel) added in lamss3 |
| `NODE_REPORT` | MOOS | string: `NAME=...,X=...,Y=...,DEP=...,TIME=...` | `handle_mail` | positions of the vehicle `vname`, newer than the last kept **[code]** | others are ignored **[code]** |
| `VEHICLE_NAME` | MOOS | string | `handle_mail` | replaces `vname` **[code]** | |
| `DB_TIME` | MOOS | double | `handle_mail` | clock for `plot_step` **[code]** | |
| `BATHY_Z` | MOOS | double, m | `handle_mail` | stored with the position, not plotted **[code]** | |
| `LOGGER_DIRECTORY` | MOOS | | | registered, not used **[code]** | |

### Publishes

None to MOOS **[code]**. To lamssDC_server, at most every `plot_step` seconds after a new
sound speed, `plot_data` for `target_id`: `ssp_measured` (the last measurements and their
depths), `ssp_binned` (the trend and the fit on the set's depths) and `ssp_base` (the baseline),
with `max_depth` in its options **[code]** **[test]**.

### Configuration

| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `display_center_host`, `display_center_port` | string, int | `localhost`, `50002` | no | lamssDC_server's websocket **[code]** |
| `eof_file` | string | `cruise_dir` + `ssp_file.nc` | no | the EEOF NetCDF file: `depth`, `num_eofs`, `eofs`, `weights`, `baseval`, `pdf_val`, `pdf_freq` **[code]** |
| `cruise_dir` | string | `$LAMSS_HOME/missions-lamss/cruise/current/data/environment/` | no | missions-lamss' environment directory, used when `eof_file` is not set **[code]** |
| `vname` | string | `unknown` | no | the vehicle **[code]**; measurements wait for one of its `NODE_REPORT`s |
| `max_depth` | double, m | 300 | no | depth to which the page scales the baseline and the fit **[code]** |
| `alpha` | double | 0.01 | no | Tikhonov regularisation of the fit **[code]** |
| `hist_length` | int | 100 | no | measurements and reports kept **[code]** |
| `plot_step` | double, s | 10 | no | least time between plots **[code]** |
| `target_id` | string | `plot_auv_eeof1` | no | page element **[code]** |

## Behaviour

- The set's depths are bins, split halfway between neighbours. A measurement in an empty bin sets
  it; one in a filled bin averages with it, so older values halve in weight each time **[code]**.
- Once more bins are filled than the set has EOFs, the weights `w` minimise
  `|E w - (c - base)|² + alpha |w|²` over the filled bins, and the fit is `base + Eᵀ w` at every
  depth **[code]**. The fit is only plotted **[code]**.
- `make_plots` builds the same figure in Python as a Bokeh `json_item`; nothing calls it
  **[code]**. Replay is a stub **[code]**.

## Running it

- The [`displays`](../missions/displays.md) component runs it on each vehicle's main subsystem in
  simulation when the environment's `ocean_model` is an `EEOF` set, with `eof_file` the set's
  file from the lamss-virtual-ocean bucket: `lm m sim irminger displays` (box 3) or with `box1`.
- It needs netCDF4 in the Display Center's Python environment (apt's `python3-netcdf4`).
- In `lm m sim irminger displays` it registered with Pelagia's lamssDC_server and sent nothing,
  since no process there publishes a sound speed at the vehicle **[test]**. After `uPokeDB` posted
  `SOUND_SPEED` on macrura's main it sent `plot_data` every 10 s, and the page showed the
  measurements at 15 m and box 3's 39-depth baseline under AUV, EEOF; BokehJS warned twice that it
  could not set initial ranges **[test]**. Posting `CTD_SOUND_VELOCITY` instead did the same
  **[test]**.

## Known issues and open questions

- In missions-lamss `SOUND_SPEED` came from iBellhop's `local_sound_speed_var`
  (`SOUND_SPEED_GRAM`: its background profile at `NAV_DEPTH`), copied by `pEchoVar_ALL`; lamss3's
  iBellhop runs in `sensor_sim` and `net_sim` without it. The lamss3 simulators publish
  `CTD_SOUND_VELOCITY` (uSimCTD_OceanModel, in `mass_bay hycom`), which eeof_plot now reads too;
  the Irminger environment has no CTD simulator, as uSimCTD_OceanModel does not read EEOF sets.
- Without the file the set is not loaded, and every sound speed raises an error, which the
  uPlot base class logs **[code]**.
- The fitted weights are not posted, e.g. as `LAMSS_ENVIRONMENT_UPDATE_IN` for uSVP_OceanModel
  **[code]**. Was that the intent? **[guess]**

## History

- From GobySoft/lamss-shared at `043f556`: `src/python/uPlot/eeof_plot.py` and
  `src/web/display-center/plots/eeof.js`, last changed in `b324cd8` (2022-11-02), copied without
  their history.
- lamss3 port: package-relative imports, `eof_file` in place of the fixed `ssp_file.nc`,
  `CTD_SOUND_VELOCITY` (commented out in the original) read as well as `SOUND_SPEED`,
  `asyncio.run`, and `scatter` for the measurements; `eeof.js` on BokehJS 3 (`height`,
  `legend_label`, `scatter`, `xaxes`/`yaxes`, `width`), and the EEOF panel back in the page.
