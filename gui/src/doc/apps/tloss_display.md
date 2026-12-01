---
title: tloss_display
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

# tloss_display

!!! warning "Inferred by Claude"
    Written by Claude from the source at `b855331`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

tloss_display (`uPlot/tloss_display.py`, class `TLossDisplay`) shows the transmission loss between
two platforms for the Display Center: it asks for a sound speed profile along the line between
them (`SVP_REQUEST`) and for a Bellhop field (`BELLHOP_REQUEST`, answered by netsim's iBellhop),
then plots the latest `tloss*.shd` field with the sound speed profile and the platforms'
positions **[code]**. The page's TLoss panel chooses the pair **[code]**.

## Interfaces

The tables are written by hand: `lamss docs extract` reads C++ only.

### Subscribes

| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `MOOS_TIME` | MOOS | double | `handle_mail` | **[code]** | not posted in lamss3 missions **[test]** |
| `TLOSS_TARGET`, `TLOSS_VEHICLE` | MOOS | string: platform name | `handle_mail` | the pair (`vehicle1`, `vehicle2`) **[code]** | reset the history and the profile **[code]** |
| `LOGGER_DIRECTORY` | MOOS | string | `handle_mail` | stored, unused **[code]** | |
| `SVP_RESPONSE` | MOOS | string: `@PB[...] request_id: 1 ... water_column ...` | `handle_mail` | the profile for the next Bellhop request **[code]** | only `request_id` 1 **[code]** |
| `NODE_REPORT` | MOOS | string: `NAME=...,X=...,Y=...,LAT=...,DEPTH=...` | `handle_mail` | positions of the pair **[code]** | |

### Publishes

| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `SVP_REQUEST` | MOOS | string: `@PB[netsim.SVP.protobuf.Request] ...` | `handle_iterate` | profile along the pair's line, `max_r` long **[code]** | every `svp_interval` s once both positions are known **[code]** |
| `BELLHOP_REQUEST` | MOOS | string: `@PB[netsim.protobuf.iBellhopRequest] ...` | `handle_iterate` | a field over the receiver grid, with the profile when one came **[code]** | every `shd_interval` s **[code]** **[test]** |
| `TLOSS_VEHICLE`, `TLOSS_TARGET` | MOOS | string | `handle_websocket` | the pair chosen on the page **[code]** | |

To lamssDC_server: `plot_data` for `plot_tloss1` (`tl_ssp`, `tl_image`, `tl_render`, `labels`,
`veh2_hist`) **[code]**.

### Configuration

| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `display_center_host`, `display_center_port` | string, int | `localhost`, `50002` | no | lamssDC_server's websocket **[code]** |
| `directory` | path | `.` | no | where Bellhop's `tloss*.env` and `tloss*.shd` appear **[code]** |
| `vehicle1`, `vehicle2` | string | `unknown` | no | the pair: source at range 0, and receiver **[code]** |
| `min_r`, `max_r`, `delta_r` | double | 0, 1000, 1e-9 | no | receiver ranges **[code]**; the default `delta_r` asks for ~10¹² ranges, so set it |
| `min_depth`, `max_depth`, `delta_z` | double | 0, 300, 1e-9 | no | receiver depths **[code]**; likewise `delta_z` |
| `svp_interval`, `shd_interval` | double, s | 30, 30 | no | request intervals **[code]** |
| `save_flag`, `save_dir`, `save_skip` | | | no | as for [btr_plot](btr_plot.md) |

### Files, devices and external programs

Reads the newest complete `<directory>/tloss*.shd` (by the suffix after the last `_`) and the
`.env` of the same name with `lib_pybellhop` **[code]**.

## Behaviour

- A field is plotted when a `.shd` newer than the last one appears and, after a pair change,
  only once its name contains `tloss_display_<vehicle1>_to_<vehicle2>` **[code]**.
- A file modified in the last second is taken to be still written, and the one before it used
  **[code]**.

## Running it

- The [`displays`](../missions/displays.md) component runs it on the topside with the topside and
  its first vehicle as the pair, `directory` the subsystem's run directory and a 10 m by 5 m grid.
- In `lm m sim mbat displays` it posts `BELLHOP_REQUEST`s but nothing answers them yet (the
  `bellhop` variant is not done), so the TLoss panel stays empty **[test]**.

## Known issues and open questions

- `if not type(dep_mask)==None` is always true **[code]**.
- `make_plots` (used only by `run_replay`) and `make_plot_data` duplicate the plot logic
  **[code]**.
- Who writes `tloss*.shd` named after `tloss_display_<pair>` in lamss3? iBellhop's output
  naming needs checking when the `bellhop` variant is done.

## History

- From GobySoft/lamss-shared `src/python/uPlot/tloss_display.py` (earlier
  `src/python/lib_pylamss/uPlotMgr/` and `uPlot/`), first commit 2020-06-22 (Oscar Viquez);
  missions-lamss' `legacy_dc` flag ran a MATLAB `tloss_display` instead.
- lamss3 port: Bokeh 3, websockets 15, `directory` defaults to `.` instead of
  `$LAMSS_HOME/missions-lamss/.tmp`; a `NODE_REPORT` it cannot read is skipped.
