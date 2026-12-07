# Concepts

*This page written by Claude*

Six kinds of concept describe a mission. Each is a class in [`lamss.mission`](../../core/src/python/lamss/mission/concept.py) that mission trees subclass.

```mermaid
flowchart TB
  cruise[Cruise<br/>datum, warp] --> fleet[Fleet]
  cruise -. sim only .-> env[Environment]
  fleet --> p1[Platform]
  fleet --> p2[Platform ...]
  p1 --> s1[Subsystem main]
  p1 --> s2[Subsystem ...]
  s1 --> c1[Component]
  s1 --> c2[Component ...]
  c1 --> pr[Process]
  env -. components .-> s2
```

| Concept | Is | Holds |
|---|---|---|
| `Cruise` | one bounded deployment | `fleet`, `environment`, `overrides`, `recording`, parameters `datum`, `warp`, `port_base`, `port_ranges` and `supervisor` |
| `Fleet` | the platforms taking part | `platforms`, `overrides` |
| `Platform` | a vehicle, mooring, ship or topside | `components`, `sim_components`, `run_components`, `replay_components`, `subsystems`, `main_subsystem`, `overrides`, parameters `type` and `modem_id` |
| `Subsystem` | part of a platform with its own processes, often its own computer | its components, a `mode`, parameters `host` and `ports` |
| `Component` | anything that contributes processes, configuration templates or parameters | `requires`, `sim_only`, `run_only`, `in_replay`, `processes`, `plugs`, `ports` |
| `Environment` | bathymetry, sound speed, currents, ice, time window; simulation only | `components`, `subsystem` |

A `Process` is not a concept but a description of one program a component launches: `name`, `command`, `priority`, `autorestart`, `startsecs`, `stopsignal` and `environment`. Each becomes a supervisord program ([Output](output.md#the-subsystems-supervisordconf)). Most come from the component's plugs ([Templates](templates.md#what-a-component-renders)).

## Classes are definitions

A mission class says what something *is* through class attributes. Nothing is instantiated by hand; [resolving](parameters.md) a cruise builds one resolved instance per use.

The examples come from the repository's cruises: `example` in core, and [`mbat`](../../mit/src/doc/missions/mbat.md) in mit. Those from `mbat` need the mit toolbox active: `lamss toolbox activate mit`, which also activates the toolboxes it requires (autonomy, virtual_ocean and sonar).

```python
class Auv(Platform):                                     # core
    params = {"type": "auv", "topside": None}
    components = [Interprocess, Health, Logging, ViewMessage, NodeReport]


class Propellor(Auv):                                    # autonomy
    components = Auv.components + [MissionManager, Ivp]


class Bluefin21(Propellor):                              # mit
    components = Propellor.components + [BluefinFrontseat, UdpAcomms, AuvBehaviors, PassiveSonar]


class Macrura(Bluefin21):                                # mit
    params = {"modem_id": 4}
```

**Inheritance** builds the taxonomy: `Propellor` is an `Auv` and inherits its parameters and components. `params` merge along the class hierarchy, so `Macrura` has `type: auv`, `topside: null` and `modem_id: 4`. Lists such as `components` do not merge: a subclass that sets one replaces it, so it extends the parent's list explicitly.

**Composition** assembles a mission: a cruise names a fleet, a fleet lists platforms, a platform lists components.

```python
class MitBf21(Fleet):
    platforms = [Resolution, Macrura(topside="resolution")]


class Mbat(Cruise):
    fleet = MitBf21
    environment = MassBay
    params = {"datum": {"lat": 42.40587, "lon": -70.5619}, ...}
```

## Entries in lists

Wherever a concept is named (a cruise's `fleet` and `environment`, a fleet's `platforms`, a platform's `components`) the entry can be:

- **a class**: `Topside`, in core's `ExampleFleet` (`platforms = [Topside]`).
- **a spec**: the class called with parameter overrides, `Macrura(topside="resolution")`, or with a name first, `Macrura("m2", modem_id=5)`. The overrides apply only to this use; see [Parameters](parameters.md).
- **a name**: `"mission_manager"` or a path `"platform/auv/propellor"`, looked up in the [registry](layout.md). Names avoid importing a class from another toolbox: sonar's `Sonar` requires `[Interprocess, "mission_manager"]`.
- **`optional("viewer")`** (components only): used when an active toolbox defines `viewer`, otherwise left out with a note on stderr. This lets a platform list a component from a toolbox, such as one with display dependencies, that is not always active. `Topside` lists the gui toolbox's `viewer` this way.
- *This item written by Claude.* **`optional("viewer", liaison_plugins=[...])`** overrides the optional component's parameters when it is used, as a spec does; when it is left out, so are they. `SeaDragon` gives its `viewer` icex's Liaison tab this way.
- *This item written by Claude.* **`by_mode(sim=..., run=..., replay=...)`** (components only): one entry that is `sim` in simulation, `run` at run time and `replay` in replay; any may be left out. `Bluefin21` lists `by_mode(sim=UdpAcomms, run=MicromodemAcomms)`, so its acomms keep their place in the list in both modes. `replace(entries, MicromodemAcomms, MicromodemAcomms(serial_port="/dev/ttyUSB3"))` replaces only the run half, as `Macrura` does.

## Names

Every resolved concept has a `name`, the key it appears under in the mission dictionary:

- **cruise, fleet, platform, environment**: the directory that holds its class (`macrura`), or the name given in a spec (`Macrura("m2")`), or a `name` class attribute.
- **component**: the directory directly beneath `component/`, so every implementation of `component/acomms/` (`acomms/udp`, `acomms/micromodem`, ...) is named `acomms`, and `BluefinFrontseat` in `component/frontseat/bluefin/` is named `frontseat`. A platform therefore has at most one of each.
- **subsystem**: the name given to `Subsystem("main", ...)`.

Two platforms of one class need names: `platforms = [Macrura("m1", modem_id=4), Macrura("m2", modem_id=5)]`. mit gives each of its vehicles a class instead, `Macrura` and `Unicorn`.

## Platforms and subsystems

A platform has `subsystems = [Subsystem("main")]` by default. Its `components`, plus `sim_components` in simulation, `run_components` at run time or `replay_components` in replay, go to its `main_subsystem` (`"main"`). Other subsystems list their own components:

```python
class Bluefin21(Propellor):
    components = Propellor.components + [BluefinFrontseat, UdpAcomms, AuvBehaviors, PassiveSonar]
    subsystems = Propellor.subsystems + [
        Subsystem("frontseat_sim", [Interprocess, Health, Logging, BluefinFrontseatSim, GpsSim],
                  mode="sim"),
        Subsystem("sensor_sim", [Interprocess, Health, Logging, Targets, PassiveSonarSim, SENSOR_SIM_LINK],
                  mode="sim")]
```

A subsystem with `mode="sim"`, `mode="run"` or `mode="replay"` exists only in that mode: in simulation `frontseat_sim` stands in for the vehicle's own computer, which `BluefinFrontseat` talks to at sea. Keyword arguments to `Subsystem` other than `components` and `mode` override its parameters (such as `host="sim"`).

## Modes: simulation, run time and replay

A mission is resolved in mode `sim` (the default), `run` or `replay`. The mode decides:

- whether the cruise's environment exists: only in `sim`;
- which subsystems exist (their `mode`);
- which of a platform's `sim_components`, `run_components` or `replay_components` are added;
- which components are dropped: `sim_only = True` components (simulators such as `BluefinFrontseatSim` and `PassiveSonarSim`) exist only in `sim`, `run_only = True` only in `run`.

*This paragraph written by Claude*
`replay` plays a recorded cruise back to the apps that display or re-process it. Nothing that transmits, commands or simulates may start, so replay keeps a component only when it says it may: its class sets `in_replay = True` (`Interprocess`, `Health`, `Logging`, `ViewMessage`, `MoosLink`, `Viewer`, `Displays`), or the platform lists it in `replay_components` or in a `by_mode(replay=...)` entry. Settings for a component that replay leaves out, from `overrides`, `.lamss/node.yml` or `--set`, apply to nothing and are skipped. Core's platforms list `Replay` (`goby_playback`) in `replay_components`; it plays nothing until given a `log`, which [`lamss mission replay --from`](cli.md#replay) sets.

Every resolved concept knows the mode as `self.mode`, and the mission dictionary has it at the top.

## Recordings

*This section written by Claude*

A `Recording` describes a session recorded at sea and kept in the [cruise data archive](../tool/data.md): like a `Process`, it is a description, not a concept of its own. A cruise names one as its `recording`, almost always in a [variant](variants.md) per session, so that `lamss mission replay <cruise> <session>` plays it ([CLI](cli.md#replay)):

```python
@variant("tethered")
class Icex20Tethered(Icex20):
    recording = Recording("2020-03-icex20", "20200311T184943", "2020-03-11T18:49:47+00:00", 7900.2,
                          datum={"lat": 71.17733, "lon": -142.40413},
                          nodes=[RecordedNode("sea_dragon", "20200311T184943", "2020-03-11T18:49:47+00:00"),
                                 RecordedNode("macrura", "20200311T183227", "2020-03-11T18:32:26+00:00")])
```

| `Recording` field | Meaning |
|---|---|
| `archive`, `session` | the cruise in the archive (`2020-03-icex20`) and the session's ID |
| `start`, `duration` | when the session starts (UTC, ISO 8601) and how long it lasts, in seconds |
| `nodes` | the logs it pairs, one `RecordedNode` each |
| `datum`, `op_box`, `params` | the cruise parameters that differ in this session; the datum moves with the ice, so it is always the session's |

| `RecordedNode` field | Meaning |
|---|---|
| `node`, `session` | the node and session the archive files its log under (`raw/<node>/<session>/`) |
| `start` | when this log starts; logs are aligned to the recording's `start` |
| `platform`, `subsystem` | where it plays: default a platform named after the node, and its main subsystem. A log can play into a platform of another name: `macrura-emulator` plays into `macrura` |
| `label` | drawn beside the platform on the Liaison map in replay, e.g. which buoy stood in for the vehicle |

Resolving, in every mode, adds the recording's parameters to the cruise as one layer beneath the `params` of the class that names it, and adds a `recording` parameter that holds the fields above, each node with its `offset` in seconds from the session's start (`lm m show <cruise> <variant> --explain recording`). It then checks that each node's platform and subsystem exist and, in replay, that the subsystem has a `replay` component. The converted logs are not needed to resolve; `lamss mission replay` finds them, converting them first if they are missing.

## Components

| Attribute | Meaning |
|---|---|
| `params` | parameters and their defaults |
| `requires` | components (classes or names) that must be in the same subsystem; a missing one is an error |
| `sim_only`, `run_only` | exist only in that mode |
| `in_replay` | may run in `replay` mode, where a component is otherwise left out |
| `processes` | `Process` entries that replace the processes the plugs configure, by name, or add others |
| `plugs` | configuration templates: `.moos` and `.bhv` plugs are assembled into the subsystem's `last.moos` and `<platform>__<subsystem>.bhv`, others are files of their own ([Templates](templates.md#plugs)) |
| `ports` | names of the TCP/UDP ports it needs ([Templates](templates.md#ports)) |

`active_plugs()` returns `plugs`; override it when the plugs, and so the processes they configure, depend on the parameters or the mode. `active_processes()` returns the processes ([Templates](templates.md#what-a-component-renders)). `environment()` returns variables for the subsystem's processes ([Templates](templates.md#environment-variables)). Inside methods, `self.params` holds the merged parameters, `self.subsystem` and `self.platform` the resolved owners.

## Environments

An environment exists only in simulation. Its `components` simulate it (ocean models, propagation, sensor simulators) and are added to every platform subsystem whose name is the environment's `subsystem` attribute (default `"sensor_sim"`). `MassBay` sets `components = [Bathymetry]` and `subsystem = "frontseat_sim"`, so Macrura's `frontseat_sim` gets `bathymetry` and Resolution, which has no such subsystem, gets nothing. Such classes are components, not environments; a toolbox may keep them under `environment/component/`.

*This paragraph written by Claude*

Simulators that belong on a vehicle's main subsystem, such as sensors sampling an ocean model at the vehicle's navigated position, go in `platform_components`, keyed by the platform's `type` parameter: `MassBayHycom` sets `platform_components = {"auv": [CtdOceanModel, AdcpOceanModel]}`, so every AUV's `main` gets a CTD and an ADCP and Resolution, a topside, gets none.

*This paragraph written by Claude*

Simulators that serve other programs in particular subsystems go in `subsystem_components`, keyed by subsystem name: `IrmingerSea` sets `subsystem_components = {"sensor_sim": [Bathymetry, SvpOceanModel], "net_sim": [Bathymetry, SvpOceanModel]}`, so uSVP_OceanModel answers the sound speed requests of uSimPassiveSonar in Macrura's `sensor_sim` and of uSimModemNetwork in Pelagia's `net_sim`, each in its own MOOS community.

## The mission dictionary

Each resolved concept turns into a plain dictionary (`to_dict()`): its `name`, its merged parameters, values from `derived()`, and its children. Templates see nothing else. `python3 -m lamss.mission show mbat` prints it:

```yaml
mode: sim
variant: null
cruise: {name: mbat, datum: {lat: 42.40587, lon: -70.5619}, warp: 1, port_base: 9000, port_ranges: {http: 50000, supervisor: 51000}, supervisor: {http_port: null, http_address: 127.0.0.1}, op_box: ..., gateway_buoy: ..., target: ..., commands: ..., acomms: ...}
fleet: {name: mit_bf21, platforms: [resolution, macrura]}
environment: {name: mass_bay, bathymetry: {kind: netcdf, file: gulf_of_maine_bathymetry.nc, depth: 100.0}, sound_speed: {surface: 1480.0, gradient: 0.001}, currents: null, ice: null, data_dir: ...}
platform:
  resolution: ...
  macrura:
    name: macrura
    type: auv
    modem_id: 4
    topside: resolution
    subsystem:
      main:
        name: main
        host: localhost
        ports: {moosdb: 9002, acomms: 9003}
        component:
          interprocess: {name: interprocess, moos: true, verbosity: WARN, community: macrura}
          health: {name: health, request_interval: 5, response_timeout: 3, expected: [gobyd, goby_moos_gateway, goby_coroner, goby_logger]}
          ...
          mission_manager: {name: mission_manager, operation_radius: 5000, ..., topside: resolution}
          ...
      frontseat_sim:
        name: frontseat_sim
        host: localhost
        ports: {moosdb: 9004, backseat: 9005}
        component:
          interprocess: {name: interprocess, moos: true, verbosity: WARN, community: macrura_frontseat_sim}
          ...
          frontseat_sim: {name: frontseat_sim, launch: {x: 0, y: 0, depth: 0, heading: 15}}
          gps_sim: {name: gps_sim, max_depth: 5, interval: 2, min_time: 15}
          bathymetry: {name: bathymetry, publish_interval: 5}
      sensor_sim: ...
```

(Shown in flow style and shortened; `show` prints block style.)

`derived()` computes values from the merged parameters and the resolved owners, such as names or lookups in the platform, so templates need no logic. `Interprocess` names each subsystem's MOOS community, `macrura` for the main subsystem and `macrura_frontseat_sim` for the other:

```python
class Interprocess(Component):
    params = {"moos": True, "verbosity": "WARN"}

    def derived(self):
        ...
        main = self.subsystem.name == self.platform.main_subsystem
        return {"community": self.platform.name if main else f"{self.platform.name}_{self.subsystem.name}"}
```

`MissionManager.derived()` copies the platform's `topside` parameter, and fails when the platform has none.

## Built-in parameters

| Concept | Parameter | Default |
|---|---|---|
| Cruise | `datum.lat`, `datum.lon` | `0.0`, `0.0` |
| Cruise | `warp` | `1` |
| Cruise | `port_base` | `9000`: the first port [allocated](templates.md#ports) to components |
| Cruise | `port_ranges` | `{http: 50000, supervisor: 51000}`: where ports declared with a range come from ([Templates](templates.md#ports)) |
| Cruise | `supervisor.http_port` | `null`: supervisord's web page uses the first port of `port_ranges.supervisor`; set it to fix another ([Output](output.md#supervisords-web-page)) |
| Cruise | `supervisor.http_address` | `127.0.0.1`: the address the web page listens on; `"*"` for every interface |
| Platform | `type` | `platform` |
| Platform | `modem_id` | `null`; when set, unique in the fleet |
| Subsystem | `host` | `localhost` |
| Subsystem | `ports` | `{}`; ports set here are used instead of allocated ones |

`name`, `subsystem` and `component` are reserved and cannot be parameters.

## Checks

Resolving fails with a message naming the class or key when:

- a cruise has no fleet, or a fleet no platforms;
- two platforms, two subsystems of a platform, or two components of a subsystem share a name;
- a component's `requires` is not met in its subsystem;
- two platforms have the same `modem_id`;
- an entry is not of the expected kind (a platform where a component belongs).
