---
title: uSimICEXMotion
toolbox: icex
kind: goby-moos-app
source: icex/src/bin/uSimICEXMotion/
inferred_by: Claude
inferred_from: 098570e
status: inferred
reviewed_by:
reviewed_on:
launched_by: [none yet]
---

# uSimICEXMotion

!!! warning "Inferred by Claude"
    Written by Claude from the source at `098570e`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

Simulates the ICEX ice camp and the hydrophone buoys around it: the camp drifts and rotates, each buoy either moves with the camp or drifts on its own floe, and the app publishes node reports for the camp and every buoy **[code]**. In the 2020 missions it ran on the topside, where `lamss_icex_tracker` used the buoy reports as the receivers' positions and pMarineViewer drew the camp **[guess]**.

## Interfaces

<!-- The tables between the GENERATED markers come from `lamss docs extract <app>`, and
`lamss docs check` (in CI) fails when they drift from the code. Rows are matched by name: the
script keeps "Meaning" and "Notes", and any cell the code does not determine (a refined
"Type / format", for example). Handler is the handling function; Where is the source file. -->

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `cfg_.beacon(i).depth_updates_var()` (built at run time) | MOOS | double | `uSimICEXMotion.cpp` | New depth of buoy *i*'s transmitter **[code]** | name built at run time: each buoy's `depth_updates_var` |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `"NODE_REPORT_HYDROPHONE_" + goby::util::as<std::string>(hydrophone_i + 1)` (built at run time) | MOOS | string: MOOS-IvP node report, `NAME=h<n>,TYPE=hydrophone,...` | `uSimICEXMotion.cpp` | Position, depth, speed and heading of buoy *n* (`NODE_REPORT_HYDROPHONE_1`, ...) **[code]** | name built at run time |
| `NODE_REPORT` | MOOS | string: MOOS-IvP node report, `TYPE=icecamp` | `uSimICEXMotion.cpp` | The camp's position, at the camp modem's depth **[code]** |  |
<!-- END GENERATED publishes -->

### Configuration

<!-- For Goby-config apps (GobyMOOSApp, Goby3): generated from the config proto (fields, types,
defaults, (goby.field).description) and the `-e` example. For CMOOSApp: generated from the
GetConfigurationParam / m_MissionReader calls. -->

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `common` | GobyMOOSAppConfig |  | no | Configuration common to all Goby MOOS applications |
| `camp_name` | string | `camp_sargo` | no |  |
| `camp_modem_depth` | double | `33` | no |  |
| `camp_drift_speed` | double |  | no | Speed in m/s to simulate the camp drifting |
| `camp_drift_heading` | double |  | no | Heading for camp drift in degrees |
| `camp_rotation_ang_vel` | double |  | no | Rotation velocity for camp in degrees/second; clockwise positive |
| `camp_start_x` | double |  | no |  |
| `camp_start_y` | double |  | no |  |
| `beacons_on_node_report` | bool | `false` | no | Also publish each buoy's report on NODE_REPORT |
| `beacon` | repeated Buoy |  | no |  |
<!-- END GENERATED config -->

Each `beacon` has `depth` (m, required), `dx` and `dy` (m east and north of the camp at the start, required), `depth_updates_var` (optional), and `motion` with `type` `BUOY_COUPLED_TO_CAMP` or `BUOY_SEPARATE_FLOW` and, for the latter, `drift_speed` (m/s) and `drift_heading` (degrees) **[code]**.

Example (the smoke test's):

```
ProcessConfig = uSimICEXMotion
{
  camp_name: "sea_dragon"
  camp_drift_speed: 0.02
  camp_drift_heading: 176
  camp_rotation_ang_vel: 0.001
  beacon { depth: 30 dx: 1400 dy: -370 motion { type: BUOY_COUPLED_TO_CAMP } }
  beacon { depth: 90 dx: 470 dy: 1560 motion { type: BUOY_SEPARATE_FLOW drift_speed: 0.05 drift_heading: 90 } }
}
```

### Files, devices and external programs

None **[code]**.

## Behaviour

- Every 10 s, starting 100 ms after a whole second, the camp moves `camp_drift_speed` × 10 s along `camp_drift_heading` and turns `camp_rotation_ang_vel` × 10 s clockwise **[code]**.
- A buoy coupled to the camp sits at its starting `dx`, `dy` rotated by the camp's total turn; a buoy on its own floe moves from its starting position at its own drift speed and heading, ignoring the camp's rotation **[code]**.
- Positions are on the MOOS local grid of the community's `LatOrigin`/`LongOrigin`, converted to latitude and longitude for the reports **[code]**.
- Buoys are named `h1`, `h2`, ... in configuration order, and their reports carry the camp's drift speed and heading even when the buoy drifts on its own **[code]**.

## Running it

No mission component launches it yet; the `icex20` cruise will. `lamss_icex_moos_smoke` runs it against a private MOOSDB with two buoys and checks that the camp and both buoys report **[test]**.

## Known issues and open questions

- `camp_name` defaults to `camp_sargo`, the ICEX 2016 camp; ICEX20's was `sea_dragon`.
- A buoy on its own floe reports the camp's speed and heading, not its own.
- The camp's report has no heading change for its rotation: `camp_azimuth` is not published.

## History

From `lamss-shared/src/moos/uSimICEXMotion`, first committed 2019-09-27 by Toby Schneider to replace `uSimICEXTracker` for ICEX20 simulation; later changes added separate buoy drift, per-buoy depths and a camp start position (2020). Ported to lamss3 with its history: the config proto is now in `lamss.icex`, and the build uses the lamss3 CMake helpers.
