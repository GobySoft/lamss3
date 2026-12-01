---
title: lamssDC_server
toolbox: gui
kind: script
source: gui/src/python/lamss_display/lamssDC_server/
inferred_by: Claude
inferred_from: b855331
status: inferred
reviewed_by:
reviewed_on:
launched_by: [displays]
---

# lamssDC_server

!!! warning "Inferred by Claude"
    Written by Claude from the source at `b855331`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

lamssDC_server is the hub of the LAMSS Display Center: it serves the Display Center's web page and
relays plots from the plot servers ([btr_plot](btr_plot.md), [tloss_display](tloss_display.md),
[small_uVis](small_uVis.md)) to every open page over a websocket, and the page's controls back to
the plot servers **[code]**. It does not plot anything itself **[code]**. Its MOOS client only
reports how many pages and plot servers are connected **[code]**; its docstring says it lets
pAntler launch the server without pCoroner alerts.

## Interfaces

The tables are written by hand: `lamss docs extract` reads C++ only.

### Subscribes

None **[code]**.

### Publishes

| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `DC_CLIENTS` | MOOS | string: `web_clients=<n>,uplot_clients=<n>` | `lamssDC_server.py`, `notify_pmc_clients` | number of open pages and connected plot servers **[code]** | on every connect and disconnect **[code]** |

### Websocket

| Message | From | To | Meaning |
|---|---|---|---|
| `web_client` | page | server | first message of a page **[code]** |
| `uplot_client`, then the community, then the name | plot server | server | first three messages of a plot server **[code]** |
| a Bokeh `json_item` (JSON with `target_id`) | plot server | server, then every page as `bokeh: <json>` | a whole plot for the page's element `target_id` **[code]** |
| JSON with `type: plot_data`, `target_id`, `data`, `opts` | plot server | server, then every page as `plot_data: <json>` | new data for the BokehJS plot already on the page (`plots/*.js`) **[code]** |
| any JSON | page | every plot server | a page control, e.g. TLoss's `{"name": "tloss-send", "veh1": ..., "veh2": ...}` **[code]** |

The server keeps the last plot and the last `plot_data` of each `target_id` and sends them to a page
when it connects **[code]** **[test]**.

### Configuration

Its `ProcessConfig` (the MOOS file is the first argument, `last.moos` by default; the second is
the process name, `lamssDC_server`):

| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `address` | string | `localhost` | no | comma-separated addresses to serve on; `-a` overrides **[code]** |
| `ws_port` | int | `50002` | no | websocket port; `--ws-port` overrides **[code]** |
| `http_port` | int | | no | port serving the page; without it the page is not served **[code]**; `--http-port` overrides |
| `web_root` | path | `share/lamss/display_center` of the install, else the source tree's | no | the page's directory; `--web-root` overrides **[code]** |
| `liaison_port` | int | | no | Goby Liaison's port, for the page's link to it **[code]** |
| `platforms` | string | | no | comma-separated platform names offered as TLoss source and target **[code]** |

`ServerHost`, `ServerPort` and `Community` come from the top of the MOOS file **[code]**.

### Files, devices and external programs

- Serves `web_root` over HTTP, `config.js` (`var lamssDC_config = {"ws_port": ..., "liaison_port": ..., "platforms": [...]}`)
  and the installed Bokeh's `bokeh*.js` under `bokeh/` **[code]** **[test]**.

## Behaviour

- Starts the HTTP server(s) in threads, then the websocket server on asyncio; one HTTP server per
  address **[code]**.
- `plot_data` messages go to pages with the `plot_data: ` prefix, anything else with
  `bokeh: ` **[code]**.
- Sends to every page or plot server concurrently and ignores failed sends; a page that closes
  is dropped when its handler ends **[code]**.
- Connects to the MOOSDB at start-up and waits up to 2 s; without a MOOSDB it keeps serving and
  pymoos keeps retrying **[code]** **[test]**.

## Running it

- The [`displays`](../missions/displays.md) mission component runs it on a topside's main
  subsystem, in the Display Center's Python environment (`lamss_display_venv`).
- `lamss_gui_display_center` starts it without a MOOSDB and checks the page, `config.js`,
  BokehJS and the relaying of a `json_item` and `plot_data` **[test]**.
- In `lm m sim mbat displays`, a page at `http://localhost:<display_center>/` showed macrura's
  uVis and, with the sonar on, its BTR **[test]**.

## Known issues and open questions

- The server keeps every plot in memory by `target_id` and never forgets one; plots of a plot
  server that has gone stay on new pages **[code]**.
- Before lamss3 it relayed a `json_item` live only when it carried `type: bokeh`, which Bokeh's
  `json_item` does not, so pages saw such plots only on reload **[code]**. Was that intended?
- No authentication: anyone who can reach the ports sees the plots and can send TLoss requests
  **[code]**.

## History

- From GobySoft/lamss-shared `src/python/lamssDC_server`, first commit 2021-02-13 (Oscar Viquez),
  which split the server out of the all-in-one `src/web/display-center/websockets/lamssDC_server.py`
  (not ported). The page was served by Apache from `/var/www/html/lamssDC`.
- lamss3 port: `lamss_display.lamssDC_server`; websockets 14+ API and `asyncio.run`; serves the
  page, `config.js` and BokehJS itself; listens on the configured addresses and ports instead of
  every address from `ip a` and port 50002; relays every `json_item` live.
  `lamssDC_replay.py` is not ported.
