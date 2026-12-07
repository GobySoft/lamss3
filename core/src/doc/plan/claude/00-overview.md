# LAMSS 3 migration: overview and roadmap

*This document written by Claude*

This is the top-level plan for turning `lamss`, `lamss-shared`, `lamss-internal` and `missions-lamss` into `lamss3`: one repository of CMake "toolboxes" that builds on current Ubuntu LTS, runs on Goby3 instead of MOOS, and is maintained as an open source project. It expands the human-written [core plan](../core.md). Each section links to a detailed plan document.

## Goals

1. **Builds on a fresh Ubuntu 22.04, 24.04 or 26.04 install** (every LTS until its end of life) with `apt` dependencies only, plus MOOS-IvP and Goby3 from their upstream packages.
2. **One repository, many toolboxes.** `core` is always on; `autonomy`, `sonar`, `virtual_ocean`, `gui`, `mit`, `hydroman` and `icex` ship in-tree but opt-in; `attic` and user toolboxes are git submodules.
3. **One CLI**, `lamss` (alias `lm`), for building, dependencies, toolbox management and running missions.
4. **A mission framework** that keeps the object-oriented cruise/fleet/platform/component model of `missions-lamss` but uses Python 3 + Jinja2 and launches with `supervisord`.
5. **Goby3 as the only middleware** at the end, with MOOS retained as a transitional dependency so that nothing has to be rewritten before it can be run.
6. **Maintainability**: CI on every toolbox, clang-format, LGPL/GPL headers, Debian packages, documented maintainers.

## Document map

| Doc | Topic |
|---|---|
| [01-source-inventory](01-source-inventory.md) | What exists in the old repos and where each piece lands (toolbox or attic) |
| [02-repository-layout-and-build](02-repository-layout-and-build.md) | Directory layout, CMake toolbox mechanism, activation, `build/usr` |
| [03-lamss-tool](03-lamss-tool.md) | The `lamss` C++ CLI on the Goby3 tool framework: init, subcommands, state files |
| [04-dependencies-ci-packaging](04-dependencies-ci-packaging.md) | Ubuntu 24.04 dependency set, CI matrix, Debian packaging |
| [05-middleware-moos-to-goby3](05-middleware-moos-to-goby3.md) | Migration levels, CMOOSApp shim, pHelmIvP to IvPico |
| [06-missions-framework](06-missions-framework.md) | Python class model, Jinja2 rendering, supervisord output |
| [07-protobuf-split](07-protobuf-split.md) | Breaking `lib_lamss_protobuf` across toolboxes |
| [08-code-style-licensing-maintenance](08-code-style-licensing-maintenance.md) | clang-format, licenses, maintainers, docs |
| [09-toolboxes](09-toolboxes.md) | Per-toolbox plans: core, autonomy, sonar, virtual_ocean, gui, mit, icex, attic |
| [10-milestone-mbat-macrura](10-milestone-mbat-macrura.md) | The first end-to-end target: Macrura in MBAT simulation |
| [11-documentation](11-documentation.md) | Documentation site, generated reference, inferred pages for ported code |
| [12-cruise-data-replay](12-cruise-data-replay.md) | Replaying recorded cruise data: on the map as if live, and through today's processing for parity |

## Guiding decisions

These are the choices the detailed plans assume. Change them here first if you disagree.

- **MOOS stays as a build dependency through Phase 3.** Goby3 ships `libgoby_moos` (`goby::moos::GobyMOOSApp`) and `goby_moos_gateway`, so every existing app can be recompiled against Goby3 + MOOS-IvP 24.8 and run unchanged while the middleware migration proceeds app by app. The alternative (rewrite first, run later) delays any runnable milestone by months.
- **The mission framework is built before the middleware shift.** It generates whatever files the apps need today (`.moos`, `.bhv`, `.pb.cfg`) and swaps templates as apps migrate. It is also the test harness for the migration.
- **`pAntler` is replaced by `supervisord` from day one** of the mission framework. There is no reason to generate the `ProcessConfig = ANTLER` block when every process will be launched from a `supervisord.conf` anyway.
- **pHelmIvP is replaced by [IvPico](https://github.com/GobySoft/IvPico)**, not by a MOOS bridge. Until IvPico's Goby app exists, pHelmIvP runs under `goby_moos_gateway`. The IvPico protobuf interface is the contract the autonomy toolbox codes against.
- **Protobuf messages are split by toolbox and get a `lamss::<toolbox>` package.** No wire compatibility with the old DCCL messages is kept: no platform in the field needs it.
- **`attic` is a submodule, not a branch.** Deprecated apps stay buildable in isolation but never block the main build.
- **HydroMAN 3 is a wrapper toolbox.** HydroMAN lives in its own git repository and runs as its own process group (`pHM3_BasicModel`, `pHM3_VelProcessor`, `iHydroMAN_Gateway`, `pHM_SensorFusion`, …). lamss3 carries a thin `hydroman/` toolbox that holds that repository as a submodule plus the lamss3-side glue: `iHydroMAN_LAMSS`, `iHydroMAN_PHINS`, the hydroman protos and the `hydroman` mission component ([02](02-repository-layout-and-build.md#wrapper-toolboxes)). The internal HydroMAN 1.x toolbox in lamss-shared (seven `pHydroMAN_*` apps, 14k lines) goes to `attic`; `autonomy` has no HydroMAN dependency.
- **Display code lives in `gui`.** Wt, FLTK, OpenGL, Bokeh and the like are large and rarely wanted on a vehicle, so every viewer, Liaison plugin and plotting server goes in the `gui` toolbox; no other toolbox needs a display library to build or run ([09](09-toolboxes.md#gui)).
- **Nothing is ported without a consumer.** An app moves out of the old repos only when a mission in `mit` or a toolbox test needs it. Everything else goes to `attic` by default.

## Phases

```mermaid
flowchart LR
  P0["Phase 0<br/>Skeleton<br/>repo layout, lamss tool, CI"]
  P1["Phase 1<br/>Core builds<br/>protobuf split, core apps on 24.04"]
  P2["Phase 2<br/>Missions<br/>Python framework, supervisord"]
  P3["Phase 3<br/>Toolboxes<br/>autonomy, virtual_ocean, sonar"]
  P4["Phase 4<br/>Middleware<br/>MOOS removed, IvPico"]
  P5["Phase 5<br/>Maintain<br/>packages, docs, icex, attic"]
  P0 --> P1 --> P2 --> P3 --> P4 --> P5
  M1(("M1: MBAT<br/>Macrura sim")):::ms
  M2(("M2: MBAT<br/>variants")):::ms
  M3(("M3: ICEX20<br/>ice camp")):::ms
  M4(("M4: no<br/>MOOSDB")):::ms
  M5(("M5: cruise<br/>data replay")):::ms
  P2 -.-> M1
  P3 -.-> M2
  P3 -.-> M3
  P4 -.-> M4
  P3 -.-> M5
  P4 -.-> M5
  classDef ms fill:#fde68a,stroke:#b45309,color:#000
```

### Phase 0: skeleton

- Create the directory layout and top-level CMake with the toolbox activation mechanism ([02](02-repository-layout-and-build.md)).
- Write the `lamss` tool on the Goby3 tool framework with `build`, `toolbox` and `dependencies` subcommands ([03](03-lamss-tool.md)). `mission` comes in Phase 2.
- CI: build each toolbox alone and all together on Ubuntu 24.04 ([04](04-dependencies-ci-packaging.md)).
- Adopt `.clang-format`, license headers and the `dependencies.yml` format ([08](08-code-style-licensing-maintenance.md)).

Exit criterion: `git clone && ./init.sh && lm b` builds an empty `core` on 22.04, 24.04 and 26.04 in CI.

### Phase 1: core toolbox builds

- Split `lib_lamss_protobuf` ([07](07-protobuf-split.md)); only the `core` portion is needed first.
- Port the core apps (`pCoroner`, `pMOOSLink`, `pViewMessage`, `pInitializer` and the shared libraries) with `git mv`-style history preservation ([09](09-toolboxes.md#core)); `iMOOS2SQL`, GEOV's feed, goes to the attic: GEOV is not supported, and Liaison's map takes over its use (decided 2026-12-01).
- Compile against Goby3 3.6, DCCL 5, Protobuf from the distribution, MOOS-IvP 24.8.1, C++17.
- Run `clang-format` once over the ported tree.

Exit criterion: `core` apps run under `goby_moos_gateway` + MOOSDB in a hand-written test configuration; CI green.

### Phase 2: mission framework

- Implement the Python package `lamss.mission` with the concept classes and the Jinja2 render step ([06](06-missions-framework.md)).
- Templates for the core apps, gobyd, goby_logger, supervisord.
- `lamss mission run|sim`.
- Port `cruise/mbat` + `auv/macrura` as the first cruise ([10](10-milestone-mbat-macrura.md)); this pulls the minimum autonomy and virtual_ocean apps along with it.
- Documentation site skeleton, `lamss docs`, getting-started, `lamss` tool and mission engine pages, and inferred pages for every app ported so far ([11](11-documentation.md)); from here on a port is done only with its page.

Order of work, now that the M1 protos and apps are merged: documentation is next, then its pages are backported into the open mission framework PRs (GobySoft/lamss3#17–#20) before they merge, then the `mbat` cruise. See [11](11-documentation.md#sequence).

Exit criterion (**M1**): `lm m sim mbat` launches a Macrura + topside simulation on one machine, and an automated test confirms Macrura reaches its first waypoints on the loiter at the commanded depth ([10](10-milestone-mbat-macrura.md#acceptance)).

### Phase 3: remaining toolboxes

- `autonomy`: mission manager, frontseat drivers, behaviors.
- `hydroman`: wrapper toolbox around the HydroMAN 3 repository.
- `virtual_ocean`: ocean model, modem network and sensor simulators.
- `sonar`: processing chains and sonar simulators actually used by the live missions.
- `gui`: Liaison plugins, the viewer mission component and the LAMSS Display Center; everything that needs a display library ([09](09-toolboxes.md#gui)).
- `icex` toolbox populated: needed for M3.
- MBAT variants (**M2**) and the ICEX20 cruise (**M3**) as the forcing functions.

### Phase 4: middleware shift

- Apps already on `GobyMOOSApp` are rewritten to native Goby3 applications.
- The LAMSS Display Center and its plot servers move from pymoos to Goby3 groups (ported unconverted in M2).
- Remaining `CMOOSApp` apps are either rebuilt on the CMOOSApp shim or retired ([05](05-middleware-moos-to-goby3.md)).
- pHelmIvP replaced by IvPico's Goby app.
- `goby_moos_gateway` and MOOSDB removed from the launch set (**M4**).

### Phase 5: maintain

- Debian packages per toolbox, release CI, documentation site, training topics (acomms sim, sonar sim, autonomy missions).
- `attic` submodule populated; old repositories archived with a pointer to `lamss3`.

### Cruise data replay (M5)

*This section written by Claude*

Recorded cruises (first the February 2016 MBAT test, then the December 2019 MBAT sea test and the ICEX 2020 sessions of the UComms 2020 paper) replayed on the Liaison map as if live, with chosen processing apps re-run on the recorded inputs and compared with what ran at sea. It starts once M2 and M3 exist and runs beside Phase 4; its last gate is that the same sessions still replay after M4. See [12-cruise-data-replay](12-cruise-data-replay.md).

## Dependency graph between work items

```mermaid
flowchart TB
  layout[Repo layout + CMake toolboxes] --> tool[lamss tool]
  layout --> ci[CI matrix]
  tool --> deps[dependencies subcommand]
  layout --> pbsplit[Protobuf split]
  pbsplit --> core[core apps port]
  core --> missions[Mission framework]
  tool --> missions
  missions --> m1[M1 MBAT sim]
  core --> auton[autonomy toolbox]
  core --> vo[virtual_ocean toolbox]
  auton --> m1
  vo --> m1
  m1 --> sonar[sonar toolbox]
  m1 --> m2[M2 MBAT variants]
  core --> icex[icex toolbox]
  core --> gui[gui toolbox]
  gui --> m2
  m2 --> m3[M3 ICEX20]
  icex --> m3
  core --> shim[CMOOSApp shim]
  shim --> mw[Per-app Goby3 rewrite]
  ivpico[IvPico Goby app] --> mw
  mw --> m4[M4 MOOSDB removed]
  m2 --> m5[M5 cruise data replay]
  m3 --> m5
  m4 -. last gate .-> m5
  m1 --> pkg[Debian packaging]
  m4 --> archive[Archive old repos]
```

## Rough schedule

Durations assume one primary developer working with AI coding agents, with review from the lab; the agents compress the mechanical porting work (history-preserving moves, CMake, formatting, template conversion) considerably. The schedule is deliberately coarse; the milestones matter more than the dates.

```mermaid
gantt
  title lamss3 roadmap (relative)
  dateFormat YYYY-MM-DD
  axisFormat %b
  section Phase 0
  Layout, CMake, CI          :p0a, 2026-11-01, 2w
  lamss tool                 :p0b, after p0a, 2w
  section Phase 1
  Protobuf split             :p1a, after p0a, 1w
  Core apps port             :p1b, after p1a, 2w
  section Phase 2
  Mission framework          :p2a, after p0b, 4w
  MBAT Macrura (M1)          :milestone, m1, after p2a, 0d
  section Phase 3
  autonomy + virtual_ocean   :p3a, after p1b, 4w
  sonar + icex               :p3b, after p3a, 4w
  MBAT variants (M2)         :milestone, m2, after p3a, 0d
  ICEX20 (M3)                :milestone, m3, after p3b, 0d
  section Phase 4
  CMOOSApp shim + rewrites   :p4a, after p3a, 8w
  IvPico integration         :p4b, after p3b, 4w
  MOOSDB removed (M4)        :milestone, m4, after p4a, 0d
  section Phase 5
  Packaging, docs, archive   :p5, after p4a, 3w
```

## Risks

| Risk | Mitigation |
|---|---|
| Old apps depend on Goby2-era APIs that Goby3's `libgoby_moos` dropped | Phase 1 is sized to find these early; the survey in [01](01-source-inventory.md) flags known API users |
| MOOS-IvP 24.8 changed behaviour/library APIs since the ~2016 era the code targets | Expected to be minimal; behaviors are rebuilt first and alone to confirm |
| Dead code gets ported "just in case" | The "nothing without a consumer" rule; the attic submodule is cheap |
| Mission framework becomes a second gpp | Framework scope is fixed to the five concepts; templates stay dumb (no logic beyond loops and conditionals) |
| IvPico not ready when Phase 4 arrives | pHelmIvP under `goby_moos_gateway` is a supported fallback indefinitely |
| Proprietary/third-party code (HydroMAN, MSEAS, Bluefin SDK) blocks open-sourcing | Inventory flags each; HydroMAN is reachable only through its toolbox, which fetches it when built, the rest go to `icex`/`mit` submodules or `attic`, never `core` |
