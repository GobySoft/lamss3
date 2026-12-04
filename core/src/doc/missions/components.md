# Mission components

*This page written by Claude*

`core` provides the components every platform needs: interprocess communication, logging and health monitoring, plus `view_message` for the MOOS apps. They live in [`core/missions/component/`](../../../missions/component), each with its templates beside it. See [Concepts](../../../../docs/missions/concepts.md) and [Templates](../../../../docs/missions/templates.md) for how components work in general.

| Component | Processes | Requires | Port |
|---|---|---|---|
| [`interprocess`](#interprocess) | `gobyd`; with `moos`: `MOOSDB`, `goby_moos_gateway` | | `moosdb` |
| [`health`](#health) | `goby_coroner` | `interprocess` | |
| [`logging`](#logging) | `goby_logger`; with `moos`: `pLogger` | `interprocess` | |
| [`view_message`](#view_message) | `pViewMessage` | `interprocess` with `moos` | |
| [`node_report`](#node_report) | `pNodeReporter` | `interprocess` with `moos` | |
| [`acomms`](#acomms) (`udp`) | `pAcommsHandler` | `interprocess` with `moos` | `acomms` |
| [`moos_link`](#moos_link) | `pMOOSLink` | `interprocess` with `moos` | |

## interprocess

[`interprocess.py`](../../../missions/component/interprocess/interprocess.py): one `gobyd` per subsystem and, while lamss still has MOOS apps, a `MOOSDB` bridged to it by `lamss_goby_moos_gateway` with the lamss [gateway plugin](../libraries/moos_gateway_plugin.md). MOOS app components add their `ProcessConfig` blocks to the subsystem's MOOS file, `last.moos`, as [plugs](../../../../docs/missions/templates.md#plugs); this component's `MOOSDB.moos.j2` plug gives the file its header.

| Parameter | Default | Meaning |
|---|---|---|
| `moos` | `true` | run `MOOSDB` and the gateway and add the MOOS file's header; `false` leaves only `gobyd` |
| `verbosity` | `WARN` | terminal verbosity of the Goby apps: `QUIET`, `WARN`, `VERBOSE`, `DEBUG1`, `DEBUG2` or `DEBUG3` |
| `gateway_plugins` | `[]` | further gateway plugins, by library file name (installed beside lamss's) or path, loaded after the lamss plugin through `LAMSS_GATEWAY_PLUGINS`; a toolbox's platform adds its own here |

| Process | Command | Configuration |
|---|---|---|
| `gobyd` | `gobyd gobyd.pb.cfg` | `gobyd.pb.cfg.j2` |
| `MOOSDB` | `MOOSDB last.moos` | `MOOSDB.moos.j2` (MOOS only) |
| `goby_moos_gateway` | `lamss_goby_moos_gateway goby_moos_gateway.pb.cfg` | `goby_moos_gateway.pb.cfg.j2` (MOOS only) |

- **Community and platform:** the MOOS community is the platform's name on its main subsystem and `<platform>_<subsystem>` on the others (`community` in the context). The Goby platform is the platform's name.
- **Socket:** each subsystem's `gobyd` listens on `gobyd` in the subsystem's run directory (or a [shorter path](../../../../docs/missions/templates.md#filters) when that is too long), so several platforms run side by side on one machine.
- **Environment:** `GOBY_INTERPROCESS` is set to the same platform and socket for the subsystem's processes, so a Goby app started from [`env.sh`](../../../../docs/missions/output.md#envsh) joins the right `gobyd` without a configuration file.
- **Tests:** it gives the subsystem's [`goby test` endpoint](../../../../docs/missions/testing.md#endpoints-from-components), named `<platform>_<subsystem>`.
- `MOOSDB` listens on the subsystem's `moosdb` port, which the gateway's configuration uses too.

`--set platform.<p>.subsystem.<s>.component.interprocess.moos=false` turns MOOS off, but only where no MOOS app is listed: `view_message` refuses to run without it.

## health

[`health.py`](../../../missions/component/health/health.py): `goby_coroner`, which asks the subsystem's Goby apps for their health and reports it.

| Parameter | Default | Meaning |
|---|---|---|
| `request_interval` | `5` | seconds between health requests |
| `response_timeout` | `3` | seconds an app has to answer |

The coroner expects (`expected_name`) every process of the subsystem with `health` set, which a Goby app's `.pb.cfg.j2` plug [sets](../../../../docs/missions/templates.md#what-a-component-renders), and adds any other app that answers. The list is `component.health.expected` in the context; for the `example` topside it is `gobyd`, `goby_moos_gateway`, `goby_coroner` and `goby_logger`. A component that gives a process of its own sets `health=True` on it if it answers Goby health requests.

## logging

[`logging.py`](../../../missions/component/logging/logging.py): `goby_logger`, writing the subsystem's interprocess messages to its log directory (`paths.log`, inside the launch's [log directory](../../../../docs/missions/output.md#logs)), and, while the subsystem runs a MOOSDB (`interprocess.moos`), `pLogger` writing its MOOS variables there as an alog (`<platform>_<subsystem>_<time>/`).

| Parameter | Default | Meaning |
|---|---|---|
| `group_regex` | `.*` | groups to log |
| `type_regex` | `.*` | types to log |
| `moos_wildcard` | `true` | pLogger logs every MOOS variable (`WildCardLogging`) |

It loads every installed `liblamss_<toolbox>_protobuf.so`, so lamss messages are logged with their types.

## view_message

[`view_message.py`](../../../missions/component/view_message/view_message.py): [`pViewMessage`](../apps/pViewMessage.md), a MOOS app, configured by a `pViewMessage.moos.j2` plug in the subsystem's MOOS file.

| Parameter | Default | Meaning |
|---|---|---|
| `generate_view_objects` | `true` | `generate_view_objects` in its `ProcessConfig` |
| `destination` | `1` | `destination` in its `ProcessConfig` |

It requires `interprocess` with `moos: true`; otherwise resolving the mission fails with `... view_message is a MOOS app: needs interprocess.moos`.

## Shared templates

The Goby apps' configurations all start with [`app.pb.cfg.j2`](../../../missions/component/app.pb.cfg.j2), in `core/missions/component/` so that every component's templates find it, which includes `interprocess`'s [`interprocess.pb.cfg.j2`](../../../missions/component/interprocess/interprocess.pb.cfg.j2):

```jinja
app {
  glog_config { tty_verbosity: {{ component.interprocess.verbosity }} }
{%- if cruise.warp != 1 %}
  simulation { time { use_sim_time: true warp_factor: {{ cruise.warp }} } }
{%- endif %}
}
{% include "interprocess/interprocess.pb.cfg.j2" -%}
```

```jinja
interprocess {
  platform: {{ platform.name | pb_string }}
  socket_name: {{ paths.run | socket_path("gobyd") | pb_string }}
}
```

so every Goby app of a subsystem shares its verbosity and `gobyd`, and runs on simulated time when `warp` is not 1. A component for another Goby app includes it the same way (`{% include "app.pb.cfg.j2" %}`), which needs `interprocess` in the subsystem. `MOOSDB.moos.j2` sets `MOOSTimeWarp` from `warp` and `LatOrigin`/`LongOrigin` from the cruise's `datum`.

Each template is beside the component in the last column; `app.pb.cfg.j2` is in `component/` itself.

| Template | Renders | For |
|---|---|---|
| `app.pb.cfg.j2` | the `app` block, then `interprocess.pb.cfg.j2` | included by the others |
| `interprocess/interprocess.pb.cfg.j2` | the `interprocess` block | `app.pb.cfg.j2` |
| `gobyd.pb.cfg.j2` | `gobyd.pb.cfg` | `interprocess` |
| `goby_moos_gateway.pb.cfg.j2` | `goby_moos_gateway.pb.cfg`: the MOOSDB port, the lamss plugin's libraries | `interprocess` |
| `MOOSDB.moos.j2` | the MOOS file's header: `ServerPort`, `Community`, `MOOSTimeWarp`, origin | `interprocess` |
| `goby_coroner.pb.cfg.j2` | `goby_coroner.pb.cfg` | `health` |
| `goby_logger.pb.cfg.j2` | `goby_logger.pb.cfg` | `logging` |
| `pLogger.moos.j2` | pLogger's `ProcessConfig` in the MOOS file | `logging`, with MOOS |
| `pViewMessage.moos.j2` | pViewMessage's `ProcessConfig` in the MOOS file | `view_message` |

## Choosing files and processes from parameters

`interprocess` runs `MOOSDB` and the gateway, and adds the MOOS file's header, only when `moos` is true. The plugs name the processes ([Templates](../../../../docs/missions/templates.md#what-a-component-renders)), so a component does this by overriding `active_plugs()` (default: `plugs`); the gateway's process is given because its command is lamss's wrapper.

```python
class Interprocess(Component):
    params = {"moos": True, "verbosity": "WARN"}
    ports = ["moosdb"]
    plugs = ["gobyd.pb.cfg.j2", "MOOSDB.moos.j2", "goby_moos_gateway.pb.cfg.j2"]
    processes = [Process("goby_moos_gateway", "lamss_goby_moos_gateway goby_moos_gateway.pb.cfg",
                         health=True)]

    def active_plugs(self):
        return self.plugs if self.params["moos"] else ["gobyd.pb.cfg.j2"]
```

The `moosdb` port is allocated whether or not MOOS runs.

## node_report

*This section written by Claude*

[`node_report.py`](../../../missions/component/node_report/node_report.py): MOOS-IvP's `pNodeReporter`, which posts the platform's `NODE_REPORT` (named after the MOOS community) from its `NAV_*` variables. pMarineViewer draws it, and the gateway plugin publishes it to Goby as `lamss.core.LegacyNodeReport` on `lamss::moos::NODE_REPORT`. `platform_type` is the platform's `type`. It is a stand-in until the `lamss_node_report` Goby app of [plan 09](../plan/claude/09-toolboxes.md) exists.

## acomms

*This section written by Claude*

[`acomms.py`](../../../missions/component/acomms/acomms.py): `pAcommsHandler`, configured from the cruise so that every platform agrees on the message set and the MAC. Its configuration is the [`pAcommsHandler.moos.j2`](../../../missions/component/acomms/pAcommsHandler.moos.j2) plug in the subsystem's MOOS file.

| Cruise parameter | Meaning |
|---|---|
| `acomms.messages` | names of message templates `messages/<name>.pb.cfg.j2`, found beside the `acomms` component in any active toolbox (`missions/component/acomms/messages/`). Each defines the macros `translator()` (its `translator_entry`) and `queue()` (its `message_entry`), and sees the platform, so a topside and a vehicle can queue a message differently |
| `acomms.slot.seconds` | the length of each slot of the derived cycle (default 12) |
| `acomms.slot.rate` | the modem rate of each platform type's slots, e.g. `{"topside": 0, "auv": 1}` (default 0) |
| `acomms.slots` | the `MAC_FIXED_DECENTRALIZED` cycle as a list of `src`, `dest` (default -1), `rate` (default 0) and `seconds`, instead of the derived one |

- The platform's `modem_id` is required.
- *This item written by Claude.* Unless the cruise lists `acomms.slots`, the cycle has one slot per platform with acomms, in the fleet's order: a platform with a `topside` sends to it, any other broadcasts. A fleet variant that adds or swaps a vehicle therefore changes the cycle with it.
- `modemidlookup.txt` maps every platform's `modem_id` to its name and type, for the translator's `name2modem_id` and `modem_id2name`.
- `pAcommsHandler` sets `VEHICLE_NAME` and `VEHICLE_TYPE`, which `pInitializer` used to set.
- `LIAISON_COMMANDER_OUT` is its multiplex variable. A protobuf message published on the gateway plugin's `lamss::goby::pAcommsHandler_multiplex` group is therefore queued for sending, as goby_liaison's commander does.

| Implementation | Driver | Notes |
|---|---|---|
| [`udp`](../../../missions/component/acomms/udp/udp.py) | `DRIVER_UDP` | listens on the subsystem's `acomms` port and sends to every other platform's (`ip`, default `127.0.0.1`) |
| [`netsim`](../../../../virtual_ocean/missions/component/acomms/netsim/netsim.py) (`virtual_ocean`) | `DRIVER_UDP` | sends through netsim's simulated acoustic network ([`net_sim`](../../../../virtual_ocean/src/doc/missions/components.md#net_sim-and-acomms-netsim)) |
| [`micromodem`](../../../missions/component/acomms/micromodem/micromodem.py) | `DRIVER_WHOI_MICROMODEM` | a WHOI Micro-Modem on `serial_port` (`serial_baud`, default 19200), or behind a TCP server (`tcp_address`, `tcp_port`); `nvram_cfg` (default `BND,1`, `IRE,1`, `pwramp.txlevel,0`) and `allowed_skew_ms` go to the driver. A platform generated without its port is an error that names the `--set` to give |

The `mit` toolbox provides `lamss_status`, `lamss_deploy` and `lamss_track` ([MBAT cruise](../../../../mit/src/doc/missions/mbat.md#acomms-messages)).

*This section written by Claude*

`core` provides [`view_point`](../../../missions/component/acomms/messages/view_point.pb.cfg.j2), [`view_polygon`](../../../missions/component/acomms/messages/view_polygon.pb.cfg.j2) and [`view_seglist`](../../../missions/component/acomms/messages/view_seglist.pb.cfg.j2): [pViewMessage](../apps/pViewMessage.md)'s `OUT_VIEW_*` (a vehicle's next waypoint and helm drawings, in lon/lat) as DCCL `lamss.core.VIEW_*`, posted as `IN_VIEW_*` where received, with the modem ID turned back into the vehicle name. The receiving pViewMessage draws them in local x/y, for pMarineViewer and, through the gateway plugin, goby_liaison's map ([viewer](../../../../gui/src/doc/missions/viewer.md#map-overlays)). They are sent to pViewMessage's `destination` (modem 1 by default) and queue below the status and tracks.

## moos_link

*This section written by Claude*

[`moos_link.py`](../../../missions/component/moos_link/moos_link.py): [pMOOSLink](../apps/pMOOSLink.md) copies MOOS variables between this subsystem's MOOSDB and the one of another subsystem of the same platform (`remote`, default `main`). It is a stand-in until those subsystems share a Goby interprocess bus.

| Parameter | Default | Meaning |
|---|---|---|
| `remote` | `main` | the other subsystem |
| `inputs` | `[]` | variables pulled from the remote (`in =`) |
| `outputs` | `[]` | variables pushed to the remote (`out =`); `LOCAL:REMOTE` renames |
