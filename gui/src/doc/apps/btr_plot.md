---
title: btr_plot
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

# btr_plot

!!! warning "Inferred by Claude"
    Written by Claude from the source at `b855331`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

btr_plot (`uPlot/btr_plot.py`, class `BTRPlot`) plots a bearing-time record (BTR) for the
Display Center: beam power against bearing for the last `hist_length` frames, the trend and latest
beam power, and the bearings of contacts **[code]**. On a topside it plots the BTR that vehicles
report (`IN_BTR_DB`) **[code]**; on a vehicle in simulation, the beamformer's own `BEAM_DATA`
**[code]**. It sends the data to [lamssDC_server](lamssDC_server.md), and the page's
`plots/btr_plot.js` (or `btr_plot2.js` for `plot_uvis2`) draws it **[code]**.

## Interfaces

The tables are written by hand: `lamss docs extract` reads C++ only.

### Subscribes

| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `MOOS_TIME` | MOOS | double | `handle_mail` | time of the latest frame **[code]** | nothing posts it in lamss3 missions, so the title shows 1970 **[test]** |
| `IN_BTR_DB` | MOOS | string: `...time=<t>,values={<dB>,...},wavenumber=<bool>,ambiguous=<bool>` | `handle_mail` | one BTR frame in dB **[code]** | without `btr_src` |
| `CONTACT_REPORT_IN` | MOOS | string with `nav_hdg=`, `bearing=` | `handle_mail` | contact bearing, plotted relative to the heading **[code]** | |
| `btr_src` (e.g. `BEAM_DATA`) | MOOS | string: comma-separated linear beam powers | `handle_mail` | one frame, converted to dB **[code]** | with `btr_src`; a frame with a negative value is stored as NaN **[code]** |
| `BEAM_ANGLES` | MOOS | string: comma-separated degrees | `handle_mail` | beam bearings **[code]** | with `btr_src`; nothing is plotted before it arrives **[code]** |
| `AEL_HEADING` | MOOS | double, deg | `handle_mail` | array heading, for absolute bearings **[code]** | with `btr_src = BEAM_DATA` |
| `BEARING_STAT` | MOOS | string with `state=`, `bearing=` | `handle_mail` | tracker bearing; state 1 relative, 2 absolute **[code]** | with `btr_src = BEAM_DATA` |

### Publishes

None to MOOS **[code]**. To lamssDC_server, every 2 s after a new frame, `plot_data` for
`target_id` with sources `btr_lines`, `btr_image`, `btr_contacts` and options `cmap` (30 dB
below the maximum), `bstat` and `timestamp` **[code]** **[test]**.

### Configuration

| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `display_center_host`, `display_center_port` | string, int | `localhost`, `50002` | no | lamssDC_server's websocket **[code]** |
| `btr_src` | string | | no | MOOS variable of linear beam powers, instead of `IN_BTR_DB` **[code]** |
| `target_id` | string | `plot_btr1` | no | page element to plot in **[code]** |
| `hist_length` | int | 100 | no | frames kept **[code]** |
| `min_angle`, `max_angle` | double | 0, 180 | no | bearing span; set from `IN_BTR_DB`'s `ambiguous` **[code]** |
| `save_flag`, `save_dir`, `save_skip` | bool, path, int | false, `./`, 0 | no | write every `save_skip`+1-th message as JSON **[code]** |

### Files, devices and external programs

Writes JSON files to `save_dir` with `save_flag` **[code]**.

## Behaviour

- The pymoos callbacks store each frame; every 2 s the asyncio loop sends the plot data if a new
  frame came **[code]**. A failure is logged and the loop goes on **[code]**.
- The image is interpolated onto evenly spaced bearings (`scipy.interpolate.interp1d`) so that
  non-uniform beams can be drawn as one image **[code]**.
- Reconnects to lamssDC_server every second while it is unreachable **[code]**.
- `make_plots` builds the same figure in Python as a Bokeh `json_item`; nothing calls it in a
  mission **[code]**, `lamss_gui_display_center` sends one **[test]**.

## Running it

- The [`displays`](../missions/displays.md) component runs it on the topside and, with
  `btr_src = BEAM_DATA` and `target_id = plot_uvis2`, on each vehicle's main subsystem in simulation.
- In `lm m sim mbat displays` with macrura's sonar on (`SONAR_CONTROL=ON`, `SONAR_PROCESS=ON`),
  the page received 47-beam frames with tracker bearings about every 4 s **[test]**. mbat's acomms
  carry no BTR, so the topside's BTR stays empty **[test]**.

## Known issues and open questions

- `MOOS_TIME` is not posted in lamss3 missions (MOOS 10's MOOSDB posts `DB_TIME`), so the
  timestamp is the epoch **[test]**. Should it use `DB_TIME` or the message times?
- `run_replay` is a stub **[code]**.

## History

- From GobySoft/lamss-shared `src/python/uPlot/btr_plot.py` (earlier `src/python/lib_pylamss/uPlot/`),
  first commit 2020-06-29 (Oscar Viquez). missions-lamss' `legacy_dc` flag ran a MATLAB `btr_plot_topside` instead.
- lamss3 port: Bokeh 3 (`width`/`height`, `scatter`), websockets 15, the server address as
  `display_center_host`/`display_center_port`; the beam-angle check compared `type()` with `None` and
  now waits for `BEAM_ANGLES`.
