---
title: small_uVis
toolbox: gui
kind: script
source: gui/src/python/lamss_display/uPlot/
inferred_by: Claude
inferred_from: b855331
status: inferred
reviewed_by:
reviewed_on:
launched_by: [displays]
---

# small_uVis

!!! warning "Inferred by Claude"
    Written by Claude from the source at `b855331`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

small_uVis (`uPlot/small_uVis.py`, class `SmalluVis`) is the Display Center's view of one vehicle:
its track in plan and in depth against x and y, the operation box and target box, a buoy, and the
towed array and cable when they are known **[code]**. It is a Python version of the MATLAB
`small_uVis` of missions-lamss' `legacy_dc` **[guess]**.

## Interfaces

The tables are written by hand: `lamss docs extract` reads C++ only.

### Subscribes

| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `NODE_REPORT` | MOOS | string: `NAME=...,X=...,Y=...,DEP=...,TIME=...` | `handle_mail` | positions of the vehicle `vname`, newer than the last kept **[code]** | others are ignored **[code]** |
| `VEHICLE_NAME` | MOOS | string | `handle_mail` | replaces `vname` **[code]** | |
| `SOUND_SPEED`, `CTD_SOUND_VELOCITY` | MOOS | double, m/s | `handle_mail` | sound speed at the vehicle's depth **[code]** | only in `make_plots` **[code]**; `CTD_SOUND_VELOCITY` (uSimCTD_OceanModel) added in lamss3 |
| `BATHY_Z` | MOOS | double, m | `handle_mail` | stored, not plotted **[code]** | |
| `AEL_HEADING` | MOOS | double | `handle_mail` | stored, not plotted **[code]** | |
| `ARRAY_X`, `ARRAY_Y`, `ARRAY_Z` | MOOS | string: comma-separated m | `handle_mail` | hydrophone positions **[code]** | |
| `CABLE_SHAPE_X`, `CABLE_SHAPE_Y`, `CABLE_SHAPE_Z` | MOOS | string: comma-separated m | `handle_mail` | tow cable, last point dropped **[code]** | |
| `MOOS_TIME`, `LOGGER_DIRECTORY` | MOOS | | `handle_mail` | title time; stored **[code]** | `MOOS_TIME` is not posted in lamss3 missions **[test]** |

### Publishes

None to MOOS **[code]**. To lamssDC_server, every 2 s once a report came, `plot_data` for
`plot_uvis1` (`op_box`, `tgt_box`, `buoy`, `node_hist`, `cable`, `array`) **[code]** **[test]**.

### Configuration

| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `display_center_host`, `display_center_port` | string, int | `localhost`, `50002` | no | lamssDC_server's websocket **[code]** |
| `vname` | string | `unknown` | no | the vehicle **[code]**; nothing is plotted until it matches a `NODE_REPORT` |
| `x_opbox`, `y_opbox` | string: comma-separated m | | no | operation box corners **[code]** |
| `tgt_box_x`, `tgt_box_y` | string: comma-separated m | | no | target box corners **[code]** |
| `buoy_x`, `buoy_y` | double, m | | no | a buoy **[code]** |
| `hist_length` | int | 100 | no | reports kept **[code]** |
| `target_id` | string | `plot_uvis1` | no | page element **[code]** |

## Behaviour

- Keeps the last `hist_length` reports of `vname`; plots positions in km **[code]**.
- The array and cable are plotted only when all six variables have arrived **[code]**.

## Running it

- The [`displays`](../missions/displays.md) component runs it on each vehicle's main subsystem in
  simulation, with the cruise's `op_box` and `gateway_buoy`.
- In `lm m sim mbat displays` the page received macrura's track every 2 s, 55 reports after a
  minute **[test]**. The array and cable are on `sensor_sim`, not on main, so they are not
  drawn **[test]**.

## Known issues and open questions

- Missions-lamss ran it on `sensor_sim`, where the array is but the vehicle's own `NODE_REPORT` is
  not; should `sensor_sim`'s pMOOSLink bring `NODE_REPORT` (or the array variables go to main)?
- `xmin`, `xmax`, `ymin`, `ymax`, `tgt_x` and `tgt_y` of the old plug are not read **[code]**.

## History

- From GobySoft/lamss-shared `src/python/uPlot/small_uVis.py` (earlier
  `src/python/lib_pylamss/uPlot/`), first commit 2020-07-07 (Oscar Viquez).
- lamss3 port: Bokeh 3, websockets 15; `NODE_REPORT`s with `DEP`/`TIME` (pNodeReporter) or `nan`
  fields are read; `CTD_SOUND_VELOCITY` is read as `SOUND_SPEED`.
