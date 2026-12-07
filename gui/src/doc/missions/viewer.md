# The viewer component

*This page written by Claude*

`viewer` ([`gui/missions/component/viewer/viewer.py`](../../../missions/component/viewer/viewer.py)) puts a graphical view of the mission on a subsystem: [goby_liaison](https://github.com/GobySoft/goby3/blob/3.0/src/doc/markdown/doc505_goby_liaison.md), Goby's web interface, and, while lamss has MOOS apps, `pMarineViewer`. It is in the `gui` toolbox so that vehicles and CI need no display packages: `core`'s [topside](../../../../core/src/doc/missions/platforms.md) lists it as `optional("viewer")`, used only when `gui` is active.

```sh
lm tb activate gui
lm dep install            # goby3-gui, for goby_liaison
lm b
lm m sim example
```

| Parameter | Default | Meaning |
|---|---|---|
| `http_address` | `localhost` | address goby_liaison serves on; `0.0.0.0` for other computers |
| `marine_viewer` | `auto` | run `pMarineViewer`: `auto`, `true` or `false` |
| `map_zoom` | 12 | initial zoom of goby_liaison's Map tab, centred on the cruise datum |
| `map_show_age`, `map_show_depth` | `true` | start the Map tab with its Show age and Show depth boxes ticked |
| `map_overlays` | `auto` | draw the [map overlays](#map-overlays): `auto` (when the installed goby_liaison supports them), `true` or `false` |
| `map_grid_spacing` | 500 | minimum metres between the overlay grid's lines |
| `map_grid_extent` | 2000 | metres from the datum to the grid's edges when the cruise has no `op_box` |
| `liaison_plugins` | `[]` | goby_liaison plugin libraries (file names in the install's `lib`), given to it in `GOBY_LIAISON_PLUGINS`; icex's Sea Dragon sets `[liblamss_icex_liaison.so]` for the [ICEX tab](../../../../icex/src/doc/libraries/liaison.md) |

| Process | Command | Configuration |
|---|---|---|
| `goby_liaison` | `goby_liaison goby_liaison.pb.cfg` | [`goby_liaison.pb.cfg.j2`](../../../missions/component/viewer/goby_liaison.pb.cfg.j2) |
| `pMarineViewer` | `pMarineViewer last.moos` | [`pMarineViewer.moos.j2`](../../../missions/component/viewer/pMarineViewer.moos.j2), a plug of the subsystem's MOOS file |

- It requires the [`interprocess`](../../../../core/src/doc/missions/components.md#interprocess) component and needs a port, `liaison`, [allocated](../../../../docs/missions/templates.md#ports) from the `http` port range (50000 by default, away from MOOS's 9000s); `lm m show <cruise>` prints it as the subsystem's `ports.liaison`, and goby_liaison serves on `http://<http_address>:<port>/`. `lm m sim` and `lm m run` print the Map tab's address, `http://<http_address>:<port>/map`, for each subsystem with a viewer (`localhost` when `http_address` is `0.0.0.0`).
- goby_liaison answers health requests, so the [`health`](../../../../core/src/doc/missions/components.md#health) component expects it. Its access log and its commander database are in the subsystem's run directory.
- In simulation every `auv` carries a viewer too ([platforms](../../../../core/src/doc/missions/platforms.md)), so each vehicle has its own goby_liaison.
- Its Commander offers the cruise's `commands` only in a subsystem with an [`acomms`](../../../../core/src/doc/missions/components.md#acomms) component, as they are sent through it; elsewhere it is empty.
- `pMarineViewer` runs only with `interprocess.moos` on. With `auto` it runs only on a topside, so that a mission opens one window, and it also needs a display (`DISPLAY` or `WAYLAND_DISPLAY`) and `pMarineViewer` on `PATH` when the mission is **generated**; `true` runs it regardless. Since this depends on the shell that generates, set `marine_viewer` explicitly where the output must not vary:

  ```sh
  lm m sim example --set platform.topside.subsystem.main.component.viewer.marine_viewer=false
  ```

*This section written by Claude*

goby_liaison's Map tab (goby3 3.6.1+60 or later) shows each vehicle from the `NodeStatus` messages on `goby::middleware::frontseat::node_status`. The lamss gateway plugin publishes them from MOOS `NODE_REPORT`. Liaison sees only its own subsystem's `gobyd`, so a topside's map shows other platforms once acomms brings their status there.

The commander offers the messages the cruise lists in `commands` (each a protobuf `type` and the Goby `group` to publish it on). For example, `mbat` lists `lamss.autonomy.LAMSS_DEPLOY` on `lamss::goby::pAcommsHandler_multiplex`, which the lamss gateway plugin hands to pAcommsHandler to send.

## Map overlays

*This section written by Claude*

goby_liaison from goby3 3.8.0 (the 3.0 branch from f0a744e0, in the `continuous` packages) draws map features (`goby/middleware/protobuf/map.proto`). With `map_overlays` on, every viewer's goby_liaison draws what GEOV drew for LAMSS:

| Overlay | Source | Layer |
|---|---|---|
| op box, light grey, width 3 | `cruise.op_box` (x/y), when the cruise has one | Op area |
| gateway buoy | `cruise.gateway_buoy` (x/y), when the cruise has one | Op area |
| x/y grid on the datum | `map_grid_spacing`, out to the op box's furthest coordinate (or `map_grid_extent`), rounded up to the spacing; the spacing widens to a 1, 2 or 5 step so that there are at most 20 lines either side of the datum | Grid |
| tracks (`<vehicle>_track_<n>`) as red diamonds | `style` on the `NodeStatus` names | Vehicles |
| a vehicle's next waypoint, with a dashed line from the vehicle; helm polygons, segment lists and circles | MOOS `OLD_VIEW_*` and `VIEW_CIRCLE`, through the [gateway plugin](../../../../core/src/doc/libraries/moos_gateway_plugin.md) | Waypoints, Helm |
| contact bearing lines, 500 m long for 180 s | `lamss_contact` over acomms, as `MAP_FEATURE` | Contacts |

The configuration sets `app.geodesy` to `cruise.datum`, which places the x/y features and adds x/y to the cursor readout.

On a topside the waypoints, helm drawings and contacts arrive over acomms, so a cruise lists the `view_point`, `view_polygon`, `view_seglist` and `lamss_contact` messages in `acomms.messages` (`mbat` and `irminger` do). The gateway plugin publishes features only when it was built against a Goby with `map.proto`.

`auto` runs `goby_liaison --example_config` once per binary when the mission is resolved and turns the overlays on if it lists `feature_group_regex`. With them off the configuration is exactly as before, so an older goby_liaison (which would reject the new fields) still starts.
