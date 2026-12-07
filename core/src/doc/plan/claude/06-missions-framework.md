# Mission framework

*This document written by Claude*

Detail for the "Missions" section of the [core plan](../core.md). The framework replaces `missions-lamss`'s `gpp` preprocessor, `.class`/`.plug`/`.def` files and `pAntler` with Python 3 classes, Jinja2 templates and `supervisord`.

## What `missions-lamss` does today (and what must survive)

| gpp-era mechanism | What it achieves | lamss3 equivalent |
|---|---|---|
| `classes/*.class` single-inheritance chain (`node` → `auv` → `bluefin-auv`) | Platform taxonomy | Python class inheritance under `platform/` |
| Mix-in classes (`acomms.class`, `passive-sonar-processing.class`, `virtual-ocean.class`) | Optional capability bundles | `Component` classes, composed into platforms |
| `*.plug` (one `ProcessConfig` block or behavior group) | Per-app config fragment | One Jinja2 plug per app or behaviour group, owned by the component that launches it; `.moos` and `.bhv` plugs are assembled into `<platform>__<subsystem>.moos` and `.bhv` |
| `all.def` → `auv.def` → `cruise.def` → `global.def` → `array.def` macro layering, last `#define` wins | Parameter overrides | Attribute dictionaries merged along the MRO plus explicit cruise/fleet/variant overrides, **first definition closest to the leaf wins** (the opposite of gpp, which silently let `auv.def` override `all.def`) |
| 143 `-D` flags in `flags.txt` | Feature switches | Variants (`lm m sim mbat hydroman`), options (`--set warp=10`), or removed (xterm/screen/popups) |
| `#ifdef simulation` / `#ifdef runtime` | Two instantiations of the same concept | `mode` in the render context plus `sim_components` / `run_components` on platforms |
| Subsystems as separate MOOS communities (`auv/macrura`, `frontseat_sim`, `sensor_sim`, `hydroman_ext`) | Parts of a platform on different computers | `Subsystem` objects; each gets its own output directory and `supervisord.conf` |
| `sim_scripts/*.sh` (60+ hand-written launch scripts) | A specific fleet + flag combination | `Cruise` subclasses and variants; `lm m sim <cruise>` |
| `@ANTLER Run = ...` + generated `ANTLER` block + `pAntler` | Process launch | `supervisord` program entries generated from the component list |
| `cruise/current` symlink, `cruise_config.sh` | Select a cruise | Argument to `lm m` |
| `data/acomms/*.pb.cfg` DCCL includes, `data/replicas`, `cruise/*/data` | Data files | `missions/data/` in the toolbox that owns the message or dataset; large environment files in S3, fetched on demand; referenced by path from the context |
| `$(MISSION_ROOT)/../lamss/lib` | Library location | `lamss env` prefix in the context |
| Unexpanded-macro check | Catch typos | Jinja2 `StrictUndefined` |

Things deliberately not reproduced: xterm/screen popups, `pMOOSBridge`/`pMOOSLink` community bridging (Goby3 interprocess replaces it; during the transition the acomms/gateway component emits `pMOOSLink` config when two MOOSDBs exist on one machine), `uXMS` auto-launch, the `goby1`/`goby2` switches. Where one of these still has a residual need, it is met in Python (a component property) or in a template, not by a new framework feature.

## Concepts

```mermaid
classDiagram
  class Concept {
    +name: str
    +params: dict
    +to_dict() dict
    +derived() dict
  }
  class Cruise {
    +fleet: Fleet
    +environment: Environment
    +datum: LatLon
    +op_region
    +acomms_network
  }
  class Fleet {
    +platforms: list~Platform~
  }
  class Platform {
    +type: auv|asv|mooring|topside|ship
    +modem_id: int
    +components: list~Component~
    +subsystems: list~Subsystem~
    +sim_components: list
    +run_components: list
  }
  class Subsystem {
    +name: main|sensor_sim|frontseat_sim|nav
    +host: str
    +components: list~Component~
  }
  class Component {
    +requires: list~type~
    +processes: list~Process~
    +plugs: list
    +ports: list or dict
    +active_processes() list
    +active_plugs() list
    +active_ports() list or dict
  }
  class Process {
    +name: str
    +command: str
    +config_template: str
    +priority: int
    +autorestart: bool
  }
  class Environment {
    +bathymetry
    +sound_speed
    +currents
    +ice
    +time_window
  }
  Concept <|-- Cruise
  Concept <|-- Fleet
  Concept <|-- Platform
  Concept <|-- Component
  Concept <|-- Environment
  Cruise *-- Fleet
  Cruise *-- Environment
  Fleet *-- Platform
  Platform *-- Subsystem
  Subsystem *-- Component
  Component *-- Process
```

- **Cruise**: bounds the deployment. Owns the datum, op region, acomms network (modem IDs, MAC, frequency band), the fleet and the environment. `mbat`, `irminger`, `arctic`, `icex20` are cruises.
- **Fleet**: the platforms that take part, with per-cruise platform parameters (which vehicle is modem 4, what loiter depth). A fleet class is reusable across cruises (`mit_bf21` = resolution + macrura + unicorn).
- **Platform**: `auv` → `propellor` → `bluefin21` → `macrura`. Has a modem ID, a default component list, and one or more subsystems. The subsystem split differs between sim and runtime: in sim, `frontseat_sim` and `sensor_sim` exist; at runtime, `main` and optionally `nav` (external HydroMAN computer) and `secondary_payload`.
- **Component**: anything that contributes processes, config templates or parameters: `ivp` (helm + behaviors), `acomms/micromodem`, `mission_manager`, `frontseat/bluefin`, `hydroman/external`, `sonar/passive_chain`, `virtual_ocean/netcdf_ocean`, `logging`, `health`. Components declare `requires` so composition errors are caught at generate time, and they can be `sim_only` or `run_only`. A platform can list a component as `optional` (the topside's `viewer`): when its toolbox is not active (`gui` for the viewer) it is left out with a note instead of failing, so vehicles and CI run without display packages.
- **Environment**: bathymetry, sound speed, currents, ice, with a time window; only instantiated for simulation. The environment owns the virtual-ocean components that simulate it (ocean models, propagation, modem network, sonar/noise/target simulators), which run in the platforms' `sensor_sim` subsystems (and the topside's). Concrete environments, nested from global to local (`atlantic/mass_bay`, `atlantic/irminger`, `arctic/beaufort`, beneath the global `Environment` base class), are mission content and live in `mit`; `core` and `virtual_ocean` hold only the base classes.

Each concept resolves to a plain `dict` (its `params` merged along the MRO, plus children's dicts) and that dict is the only thing templates see.

## Directory layout

Per toolbox, mirroring the class tree. A directory `x/` holds `x.py` defining class `X`; subdirectories are subclasses.

```
core/missions/
├── cruise/                               # Cruise, Fleet, Platform, Component, Environment are in lamss.mission
├── fleet/
├── platform/
│   ├── auv/auv.py                        # class Auv(Platform)
│   ├── topside/topside.py
│   └── mooring/mooring.py
├── component/
│   ├── logging/logging.py                # goby_logger, glog config
│   ├── health/health.py                  # goby_coroner
│   ├── interprocess/interprocess.py      # gobyd (+ MOOSDB + gateway during transition)
│   ├── acomms/acomms.py                  # gobyd intervehicle block / pAcommsHandler
│   │   ├── micromodem/micromodem.py
│   │   ├── udp/udp.py
│   │   └── netsim/netsim.py
├── environment/                          # concrete environments live in mit
├── templates/                            # Jinja2, one per process config: gobyd.pb.cfg.j2 ...
└── data/                                 # acomms DCCL configs, replicas, modem id lookup

autonomy/missions/
├── platform/auv/propellor/propellor.py
│   └── bluefin21/bluefin21.py
├── component/ivp/ivp.py                  # pHelmIvP now, IvPico later; owns bhv templates
│   └── behaviors/*.bhv.j2
├── component/mission_manager/...
├── component/frontseat/{bluefin,hybrid,embedded}/...
└── templates/

gui/missions/
└── component/viewer/viewer.py            # liaison, pMarineViewer (transition), OpenCPN interface

virtual_ocean/missions/
└── environment/component/                # components attached to the Environment, not the platform
    ├── ocean_model/{netcdf_ocean,gdem,noaa_bathy}/...
    ├── modem_sim/{netsim,usim_modem_network}/...
    ├── sonar_sim/{passive,active,towed_array,noise,targets}/...
    └── sensor_sim/{ctd,adcp,gps,dvl,phins}/...

sonar/missions/
├── component/sonar/{passive_chain,active_chain,durip,tetra}/...
└── data/arrays/<array>/                  # array geometry (from auv/arrays/*)

hydroman/missions/
├── component/hydroman/hydroman.py        # iHydroMAN_LAMSS + iHydroMAN_PHINS on main; HM3 apps on the nav subsystem
└── templates/                            # pHM3_BasicModel, pHM3_VelProcessor, iHydroMAN_Gateway, pHM_* .moos fragments

mit/missions/
├── cruise/{mbat,irminger,icex20}/...
├── fleet/{mit_bf21,mit_bf21_hybrid,icex_camp}/...
├── platform/auv/propellor/bluefin21/{macrura,unicorn}/...
├── platform/topside/resolution/...
├── platform/mooring/hydrohole/...
├── environment/{atlantic/{mass_bay,irminger},arctic/beaufort}/...   # global -> local; environment/ itself is the global level
└── templates/                            # cruise-specific overrides only
```

Class discovery: `lamss.mission.registry` walks each active toolbox's `missions/` tree, imports every `<dir>/<dir>.py`, and registers classes by their path (`platform/auv/propellor/bluefin21/macrura`) and short name (`macrura`). Toolboxes extend each other's trees by placing a subdirectory at the same path (the `mit` toolbox adds `bluefin21/macrura` beneath `autonomy`'s `bluefin21`). A name clash is an error.

The base classes live in the `lamss.mission` package and are the roots of the trees (`cruise/`, `fleet/`, `platform/`, `subsystem/`, `component/`, `environment/`), so no toolbox defines them. The merged trees are importable as the `missions` package (`from missions.platform.auv import Auv`, wherever `auv.py` lives); the other `.py` files in a directory hold its variants. A directory holds one class, which subclasses the class of the directory above it. A component's name in the context is its directory beneath `component/` (every `component/acomms/*` implementation is `acomms`); a platform's is its directory, or the name given in the fleet (`Topside("ship")`).

## Rendering pipeline

```mermaid
sequenceDiagram
  participant CLI as lamss mission sim mbat
  participant R as registry
  participant C as Cruise('mbat')
  participant J as Jinja2
  participant S as supervisord
  CLI->>R: load active toolboxes' missions/ trees
  CLI->>R: resolve cruise mbat, apply variant, --set
  R-->>C: instantiate cruise -> fleet -> platforms -> subsystems -> components
  C->>C: validate (requires, modem id uniqueness, ports)
  C->>C: context = cruise.to_dict() (+ mode, paths, env)
  C->>C: write context.yaml into mission build dir (debugging)
  loop each platform / subsystem / process
    C->>J: render template with context (StrictUndefined)
    J-->>C: missions/build/<cruise>/<platform>/<subsystem>/<process>.pb.cfg
  end
  C->>J: render supervisord.conf per subsystem (+ merged sim conf)
  CLI->>S: supervisord -c missions/build/<cruise>/sim/supervisord.conf
  S-->>CLI: lamss mission status | supervisorctl tail -f macrura:pLamssMissionManager
```

### Context dict shape

```python
{
  "mode": "sim",                        # or "run"
  "cruise": {"name": "mbat", "datum": {"lat": 42.40587, "lon": -70.5619}, "op_region": {...},
             "acomms": {"frequency_hz": 4000, "bandwidth_hz": 1000, "mac": "fixed", "slots": [...]},
             "ship": "resolution", ...},
  "fleet": {"name": "mit_bf21", "platforms": ["resolution", "macrura", "unicorn"]},
  "platform": {"name": "macrura", "type": "auv", "modem_id": 4, "max_depth": 190, ...},
  "subsystem": {"name": "main", "host": "localhost", "ports": {"gobyd": 9004, "moosdb": 9000}},
  "component": {"ivp": {...}, "acomms": {"driver": "netsim", ...}, "hydroman": {"host": "localhost", "port": 9604}},
  "environment": {"name": "mass_bay", "bathymetry": "/.../mbat_lg_9840.nc", "sound_speed": ...},
  "paths": {"prefix": "/.../build/usr", "data": {...}, "log": "/.../missions/log/2026-11-03T14-00Z/macrura/main",
            "run": "/.../missions/run/mbat/macrura/main", "proto_libs": ["liblamss_core_protobuf.so", ...]},
  "platforms": {"resolution": {...}, "unicorn": {...}}   # the other platforms, for contact/modem tables
}
```

The full context dict is also written as `context.yaml` into the mission build directory before any template is rendered, so a mission author can see exactly what the templates saw. Templates are plain Jinja2 with loops and conditionals only; anything needing arithmetic or lookups is computed in Python and placed in the dict (the gpp `#eval` lines become properties on the component). Custom filters: `pb_string` (quote/escape for TextFormat), `latlon`, `utm`.

### Parameter precedence

```mermaid
flowchart LR
  d1[Component defaults] --> d2[Platform class MRO<br/>Platform -> Auv -> Bluefin21 -> Macrura] --> d3[Fleet per-platform overrides] --> d4[Cruise overrides] --> d5[Variant] --> d6[--set key=value]
```

Later boxes override earlier ones. Each level is an explicit dict, so `lm m generate mbat --explain platform.macrura.max_depth` can print where a value came from. A class sets its own `params`; a list entry can be a spec that overrides parameters where it is used (`components = [Logging(level="DEBUG")]`, `platforms = [Macrura(modem_id=4)]`); a cruise or fleet sets anything else with `overrides` keyed by dotted path (`{"platform.macrura.max_depth": 150}`). Every key is such a path into the mission dict (`platform.macrura.subsystem.main.component.logging.level`); a bare key is a cruise parameter (`--set warp=10`). Overriding a key that no lower layer defines is an error, so typos do not pass silently. A variant's own `params`, `overrides` and spec entries form the variant layer, wherever its class sits in the MRO. This fixes the gpp gotcha where `auv.def` silently overrode `all.def`.

## Variants

A variant is a class decorated with `@variant("name")` that subclasses a concept and is applied only when requested. Variants may change params, add or remove components, or swap a component implementation. Each variant lives in its own file next to the base class (`macrura.py` is the base; `macrura_hybrid.py`, `macrura_hydroman.py` are variants).

```python
# mit/missions/platform/auv/propellor/bluefin21/macrura/macrura.py
class Macrura(Bluefin21):
    params = dict(modem_id=4, max_depth=190, low_speed=1.2, high_speed=2.0)
    components = Bluefin21.components + [TetraHoming, PassiveSonarChain.with_array("durip")]
    sim_components = [FrontseatSim(UMVSBluefin), SensorSim(PassiveSonarSim, NetcdfOcean)]
```

```python
# mit/missions/platform/auv/propellor/bluefin21/macrura/macrura_hybrid.py
@variant("hybrid")
class MacruraHybrid(Macrura):
    components = replace(Macrura.components, FrontseatBluefin, FrontseatHybrid)
    sim_components = [FrontseatSim(UnderseaVehicleVlamss, ActuatorMapXL, ControlEngine)]
    params = dict(glideslope=(-30, 30))
```

```python
# mit/missions/platform/auv/propellor/bluefin21/macrura/macrura_hydroman.py
@variant("hydroman")
class MacruraHydroman(Macrura):
    components = Macrura.components + [Hydroman, PhinsIns]          # from the hydroman toolbox
    subsystems = Macrura.subsystems + [Subsystem("nav", components=[Hydroman.nav_side])]  # HM3 process group
```

Only one variant is named on the command line (`lm m sim mbat hybrid_hydroman`). Combinations are defined in a file as a named variant that inherits from the variants it combines (`class MacruraHybridHydroman(MacruraHydroman, MacruraHybrid)` in `macrura_hybrid_hydroman.py`), so every runnable configuration has a name, a file and a git history. Conflicts in such a combination (two parents replacing the same component differently) are reported at import time, not resolved silently. The combination's lists (`components`, `subsystems`, ...) are merged from each parent's changes to the common base, so `MacruraHybridHydroman` needs no body unless its parents conflict, in which case setting the attribute in the combination resolves it. `replace(list, Old, New)` and `remove(list, Old)` edit inherited lists. A variant name may be defined for several concepts (`hybrid` on each AUV); it must apply to something in the cruise.

Cruise and fleet variants work the same way (`@variant("two_auv")` adds `unicorn`; `@variant("smoke")` shrinks the fleet to one AUV + topside for CI).

### Flag mapping

The 143 `flags.txt` entries map to:

| gpp flag(s) | Becomes |
|---|---|
| `hydroman_ext` (→ `hydroman`), `hybrid_uuv`, `xl_hybrid`, `passive`, `active`, `bearingsim`, `icex_tracker`, `netsim`, `netsim_udp`, `tcp_modem`, `hw_modem`, `mseas`, `gdem`, `hycom`, `lamss_dc` | Variants on the platform, fleet or cruise (positional `variant` argument) |
| `iris`, `ufld` | Removed (IRIS modem and uField are not carried forward) |
| `warp=xx`, `run=xx`, `payload_ip=`, `frontseat_ip=`, `topside_ip=`, `bluefin_ip=` | `--set warp=10`, `--set platform.macrura.subsystem.main.host=…` |
| `simulation`, `runtime` | `sim` vs `run` subcommand |
| `frontseatsim`, `sensorsim`, `auv=xx` | Subsystem selection (`--subsystem`) and `--platform` |
| `quiet`, `screen`, `ums`, `no_pmv`, `generate_only`, `no_debug_logs` | `--generate`, log-level option, viewer component on/off; xterm/screen gone |
| `geo_msgs`, `goby1` | Removed (GEO messages are the only kind; Goby3 only) |
| `hydroman`, `auto_model_id` (internal HydroMAN 1.x), `hydroman_3` (selects HM3 apps inside `hydroman_ext`) | Removed; the `hydroman` variant always means HydroMAN 3 from the `hydroman` toolbox, and errors if that toolbox is not active |

## Output

```
<toolbox>/missions/
├── build/<cruise>/
│   ├── <platform>/<subsystem>/
│   │   ├── supervisord.conf          # [program:x] per process, [group:<platform>_<subsystem>]
│   │   ├── context.yaml              # the full context dict the templates saw
│   │   ├── gobyd.pb.cfg
│   │   ├── goby_logger.pb.cfg
│   │   ├── pLamssMissionManager.pb.cfg
│   │   ├── macrura__main.moos        # transition only: the .moos plugs of MOOSDB, the MOOS apps, the gateway
│   │   ├── macrura__main.bhv         # the .bhv plugs
│   │   └── env.sh                    # PATH, LD_LIBRARY_PATH, LAMSS_* for the processes
│   └── sim/supervisord.conf          # [include] of every selected subsystem conf, one supervisord
├── log/<UTC timestamp>/<platform>/<subsystem>/   # supervisord stdout/stderr, goby_logger .goby, glog
└── run/<cruise>/<platform>/<subsystem>/          # pid, sockets, pty loopbacks, scratch
```

The `missions/build`, `log` and `run` directories live in the toolbox that owns the cruise (`mit/missions/...`), matching the core plan's layout; `lm m` prints the paths it used.

As built, the directories are keyed by instance (`<cruise>[_<variant>]`, or `--instance`) rather than by cruise, so a variant or a test can run beside the plain cruise: `build/<instance>/` also holds `mission.yaml` (the whole mission dict) and `<mode>/supervisord.conf` (`sim/` or `run/`); logs go to `log/<instance>/<UTC time>/` and `run/<instance>/log` links to the current one, so generated files name only the stable link and generating twice gives identical bytes. Templates are found in the cruise's directory (cruise-specific overrides), then the component class's directories along its MRO, then every active toolbox's `missions/templates/` (later toolboxes first). A component lists its templates as `plugs`: `.moos` and `.bhv` plugs are assembled, in component order, into the subsystem's `<platform>__<subsystem>.moos` and `.bhv`, and any other plug (Goby `.pb.cfg` included) is a file of its own; a component can also name the ports it needs (`ports = ["moosdb"]`, allocated per subsystem from `cruise.port_base`, or `ports = {"liaison": "http"}` from `cruise.port_ranges.http`, unless the subsystem's `ports` parameter sets them; supervisord's web page takes the first port of `port_ranges.supervisor`) and add variables to its processes' environment (`environment()`). A unix socket path too long for `sun_path` moves to `$TMPDIR/lamss-<uid>/<hash>_<name>` (for example `<hash>_supervisor.sock`).

### supervisord

One `supervisord` instance per machine. `sim` on one machine merges every subsystem's fragment; `run --platform macrura --subsystem main` uses only that fragment. Generated entries look like:

```ini
[group:macrura_main]
programs=macrura_main_gobyd,macrura_main_pLamssMissionManager

[program:macrura_main_gobyd]
process_name=gobyd
command=gobyd gobyd.pb.cfg
directory=%(here)s
priority=10
autorestart=unexpected
stdout_logfile=%(here)s/../../../../run/mbat/log/macrura/main/gobyd.out
environment=LAMSS_PLATFORM="macrura",LAMSS_WARP="1",...

[program:macrura_main_pLamssMissionManager]
process_name=pLamssMissionManager
command=pLamssMissionManager macrura__main.moos
priority=50
startsecs=2
```

`priority` is derived from component ordering (interprocess → health/logging → sensors → autonomy → viewers) so `gobyd`/MOOSDB are up before clients, replacing `MSBetweenLaunches`: it is `10 × (component index + 1) + process index` in the subsystem's component list, unless a `Process` sets it. Program names are prefixed with the group (supervisord needs them unique), while `process_name` keeps the plain name, so `supervisorctl` shows `macrura_main:gobyd`. supervisord mangles quotes in `environment=`, so variables holding quotes (`GOBY_INTERPROCESS`) go only into `env.sh`. `lamss mission status|stop|tail` wrap `supervisorctl` against the right socket. supervisord's HTTP monitor (`inet_http_server`) is enabled optionally (`--set supervisor.http_port=9001`) for watching a vehicle from topside. The health component is planned to install an [event listener](http://supervisord.org/events.html) that publishes process state to Goby (`lamss.core.ProcessHealth`), taking over `pCoroner`'s role; until then it configures goby_coroner, which covers the Goby apps.

## Testing missions

*This section written by Claude*

`lamss mission test <cruise> [variant] [-- <goby test run options>]` checks a running mission with [`goby test`](https://github.com/GobySoft/goby3/blob/3.0/src/doc/markdown/doc010_cli.md#goby-test). A cruise keeps its test files in `test/` beside its class (`core/missions/cruise/example/test/example.yml`); they hold only the `test:` section and name endpoints `<platform>_<subsystem>`. For each file the command generates the mission as instance `<cruise>[_<variant>]_test` with a free block of ports (unless `--set port_base=` is given), writes `build/<instance>/test/mission.yml` with

- one endpoint per subsystem whose component returns settings from `test_endpoint()` (the interprocess component: its gobyd's zeromq settings), and
- one fixture, `lamss mission sim ... --execute --foreground`, ready on its `all N processes RUNNING` line and stopped with SIGINT,

and a wrapper that includes it and the test file, then runs `goby test run` on the wrapper with `-l` for each installed `liblamss_<tb>_protobuf.so` and `-D` values from the context: `LAMSS_ROOT`, `LAMSS_PREFIX`, `LAMSS_INSTANCE`, `LAMSS_CRUISE`, `LAMSS_RUN`, `CRUISE_<param>`, `PLATFORM_<platform>_<param>` (scalars, dots as `_`), `PORT_<platform>_<subsystem>_<name>`, `RUN_<platform>_<subsystem>` and `LOG_<platform>_<subsystem>`. Its exit status is `goby test`'s (0 pass, 1 fail, 2 could not run). In CMake, `lamss_add_mission_test(NAME <n> CRUISE <c> [VARIANT <v>] TEST <file> [SET k=v...] [WAIT s])` registers one in ctest, using `GOBY_EXECUTABLE` from `find_package(goby)` or `goby` on `PATH`; it runs the installed mission, so it belongs after `install` (as in `lamss build --test`).

## Visualizing a mission

*This section written by Claude*

`lamss mission visualize <cruise> [variant]` draws the resolved mission as a Graphviz graph, so a user can see the whole tree from the cruise down to each process without reading the classes or the generated files. It works from the same resolved `Mission` as `show` and `generate`, so it shows what would actually run, variants and `--set` included.

```sh
lm m visualize mbat                           # writes mbat.svg (and mbat.dot)
lm m visualize mbat hydroman -o hydroman.png  # format from the extension: svg, png, pdf or dot
lm m visualize mbat --platform macrura        # one platform only
lm m visualize mbat --mode run --platform macrura
lm m visualize mbat --depth subsystem         # stop at subsystems (or platform, component)
```

What it draws:

- **The tree:** cruise → fleet → platforms → subsystems → components → processes, one Graphviz cluster per platform and one per subsystem. Each node is labelled with its name and class, plus key parameters: the platform's `modem_id` and `type`, the subsystem's mode and allocated ports, and the component's non-default parameters (`--params all` for every one).
- **The environment:** its own node, with an edge to each subsystem its `components` or `subsystem_components` join and to each main subsystem its `platform_components` join.
- **Relations between platforms and subsystems:** dashed edges for a platform's `topside`, MoosLinks between subsystems (labelled with the variable count), and the acomms network as edges between modem ids from the cruise's `acomms.slots`.
- **Where things came from:** a concept replaced by a variant is highlighted and labelled `Macrura → MacruraHydroMAN (hydroman)`. Sim-only and run-only parts are drawn dashed, and an `optional()` component that was left out is shown greyed with its note. `--explain` adds the class's file to each node's tooltip in SVG output.

How it works:

- A small `lamss.mission.graph` module walks the `Mission` and writes DOT text itself, so it adds no Python dependency.
- The command runs Graphviz's `dot` to make the image. Graphviz (apt `graphviz`) is an optional dependency of `core`: without it the command writes the `.dot` file and says how to install it.
- The DOT output is deterministic (sorted, no addresses or timestamps), so it can be checked against a golden file.

Tests:

- A golden `.dot` for the core `example` cruise.
- A variant case: `mbat hydroman` shows the substitution and the `nav` subsystem.
- When `dot` is installed, a check that the DOT renders.

Docs: an entry in `docs/missions/cli.md`, with the rendered `example` graph as its figure.

## Runtime (vehicle) deployment

- `lm m run <cruise> --platform macrura --subsystem main` on the payload computer generates into the local `missions/build` and starts supervisord. A `--remote host` option rsyncs the generated directory to the target and runs there, replacing the ad-hoc `payload_ip`/`rsync` plugs.
- On a vehicle, supervisord must come up at boot: `lamss mission install-service <cruise> --platform P --subsystem S` writes a systemd unit (`lamss-mission@<platform>-<subsystem>.service`) that runs `supervisord -n` on the generated configuration, so the mission survives reboots and can be started, stopped and journaled with `systemctl`.
- Hardware addresses (`/dev/ttyUSB1`, modem pool IPs, frontseat IPs) are platform/subsystem params with `run`-mode defaults; sim mode supplies loopbacks and simulator endpoints instead.
- Nothing in `missions/build` is committed; a `lamss mission freeze` copies it into `log/<timestamp>/config/` so a field run's exact configuration is logged.

*This section written by Claude*

A third mode, `replay`, is planned in [12-cruise-data-replay](12-cruise-data-replay.md): recorded logs take the place of the vehicle, its simulators and acomms. It needs `by_mode` to stop giving every mode other than `sim` the `run` entry, and it is what `freeze` is for: a frozen configuration beside the logs makes a field run replayable.

## Transition: emitting MOOS files

Until M4, components that launch MOOS apps contribute their `ProcessConfig` blocks as `.moos` plugs, assembled into the subsystem's `<platform>__<subsystem>.moos` after the `interprocess` header, and the helm's behaviours come as `.bhv` plugs assembled into `<platform>__<subsystem>.bhv`. The MOOS apps are still launched by supervisord individually (`pApp macrura__main.moos`), never by `pAntler`. When an app is rewritten to Goby3 its component switches from a `.moos` plug to a `.pb.cfg` plug and nothing else changes.

## Implementation plan

| Step | Deliverable |
|---|---|
| 1 | `lamss.mission` package skeleton: registry, `Concept` base, MRO param merge, `to_dict`, `--explain` |
| 2 | Jinja2 renderer, StrictUndefined, filters, output tree, `supervisord.conf` generation, `lm m` wiring |
| 3 | `core` components: interprocess (gobyd + MOOSDB + gateway), logging, health; `gui`'s viewer component |
| 4 | Topside platform + MBAT environment + `mbat` cruise with topside only: `lm m sim mbat` launches gobyd/liaison/logger |
| 5 | Port `auv/macrura` baseline: platform chain, ivp, acomms, mission manager, frontseat sim, passive sonar chain, virtual ocean (M1, see [10](10-milestone-mbat-macrura.md)) |
| 6 | Variants: `hybrid`, `hydroman`, `hybrid_hydroman`, `two_auv`, `smoke`; CI smoke test |
| 7 | `irminger`, then `icex20` (M3) with their environments |
| 8 | Port remaining live platforms (unicorn, hydrohole mooring, resolution ship) |

Unit tests: registry discovery over a fixture tree, MRO merge order, variant composition, template rendering against golden files, supervisord conf validity (the tests start a real supervisord on the generated conf and stop it).

*This section written by Claude*

Status: steps 1–3 are built, and step 4 without the MBAT content: `core/missions/` has the `interprocess` (gobyd, MOOSDB, `lamss_goby_moos_gateway`; `moos: false` drops the last two), `logging` (goby_logger), `health` (goby_coroner, expecting each process created with `health=True`) and `view_message` (pViewMessage) components, the `auv`, `topside` and `mooring` platforms, a `synthetic` environment and an `example` cruise (`example_fleet`: one topside) whose `test/example.yml` checks `gobyd`, `goby_logger`, `goby_coroner` and `goby_moos_gateway` are healthy and that a `NODE_REPORT` makes the round trip Goby → gateway → MOOS → gateway → Goby. ctest runs it (`lamss_core_mission_example`), and the `mission` CI job runs `lamss mission sim|status|test|stop example`. The shared Goby templates include `app.pb.cfg.j2` (glog verbosity, sim time when `warp` ≠ 1, interprocess block). `gui/missions/component/viewer` adds goby_liaison and, when it is installed and a display is set (or `marine_viewer: true`), pMarineViewer; the topside lists it as `optional("viewer")`. `lamss mission visualize` draws the resolved mission with `lamss.mission.graph`, which writes DOT itself and renders it with Graphviz when `dot` is installed; it also marks what a variant added, and joins the acomms slots in one edge per pair of modems. Not built yet: pLogger, the supervisord event listener for process health (goby_coroner covers the Goby apps meanwhile), `lamss mission install-service`, `freeze`, `--remote`.

## Open questions for the human plan

- Context is a plain dict (decided), dumped to `context.yaml` for debugging.
- One `supervisord` per machine with groups (decided).
- The `sim_scripts` directory encodes ~60 scenario combinations. Most are historical; the plan ports `mbat` baseline/hybrid, `irminger` and `icex20` (with HydroMAN 3 replacing the internal toolbox) as named variants and leaves the rest to `attic`.
