---
title: iHydroMAN_LAMSS
toolbox: hydroman
kind: moos-app
source: hydroman/src/bin/iHydroMAN_LAMSS/
inferred_by: Claude
inferred_from: 551e88a
status: inferred
reviewed_by:
reviewed_on:
launched_by: []
---

# iHydroMAN_LAMSS

!!! warning "Inferred by Claude"
    Written by Claude from the source at `551e88a`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

iHydroMAN_LAMSS is the vehicle's side of HydroMAN 3 **[code]**. It runs on the vehicle's main
subsystem, sends the frontseat's attitude, depth, altitude, GPS, DVL and propeller RPM (a Bluefin's,
or a hybrid UUV's actuators and mode) to
`iHydroMAN_Gateway` over TCP, and publishes HydroMAN's navigation solution as `HYDROMAN_NAV_DATA`
**[code]**, which pLamssMissionManager turns into `NAV_*` when `navigating_with_hydroman` is set
**[code]**.

## Interfaces

<!-- The tables between the GENERATED markers come from `lamss docs extract <app>`, and
`lamss docs check` (in CI) fails when they drift from the code. Rows are matched by name: the
script keeps "Meaning" and "Notes", and any cell the code does not determine (a refined
"Type / format", for example). Handler is the handling function; Where is the source file. -->

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `LAT_ORIGIN` | MOOS |  | `HydroMAN_LAMSS.cpp` | New UTM origin latitude; resets the geodesy and sends HydroMAN a UTM datum update **[code]** | Ignored unless it differs from the current origin, which starts as the mission's `LatOrigin` **[code]** |
| `LONG_ORIGIN` | MOOS |  | `HydroMAN_LAMSS.cpp` | New UTM origin longitude, as `LAT_ORIGIN` **[code]** |  |
| `IFS_DATA_IN` | MOOS |  | `HydroMAN_LAMSS.cpp` | iFrontSeat's `InterfaceData`: attitude, depth, altitude and position (sent as IMU, depth, altitude and GPS data), and the Bluefin thruster RPM (sent as the main propeller's actuator value) **[code]** |  |
| `IFS_RAW_IN` | MOOS |  | `HydroMAN_LAMSS.cpp` | Raw Huxley sentences: `$BFNVG` sets whether GPS is locked (quality 1), `$BFDVL` is sent as DVL data **[code]** |  |
| `HYDROMAN_ICEX_TRACK_UPDATE` | MOOS |  | `HydroMAN_LAMSS.cpp` | `lamss.hydroman.HydromanInternal` with a `track_update`: an external position fix (local x/y, standard deviations, correlation), sent as track data **[code]** |  |
| `VEHICLE_NAME` | MOOS |  | `HydroMAN_LAMSS.cpp` | Name given to the solution and its node report **[code]** |  |
| `GLIDER_MODE` | MOOS | string | `HydroMAN_LAMSS.cpp` | `ACTIVE` sends HydroMAN the gliding mode (`glider_mode_id`), anything else the propelled one **[code]** | registered only with `hybrid_actuators` **[code]** |
| `ACTUATOR_DATA` | MOOS | `lamss.autonomy.hybrid_uuv.Sim` | `HydroMAN_LAMSS.cpp` | pActuatorMap_HybridUUV's actuator commands; those listed in `hybrid_actuators` are sent to HydroMAN with the value it reads **[code]** | registered only with `hybrid_actuators` **[code]** |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `I_HYDROMAN_RAW_IN` | MOOS |  | `HydroMAN_LAMSS.cpp` | Every message from HydroMAN, as text **[code]** |  |
| `HYDROMAN_NAV_DATA` | MOOS | string | `HydroMAN_LAMSS.cpp` | HydroMAN's solution as a goby frontseat `NodeStatus` (local and global fix, depth, speed, attitude, position source) **[code]** | Only when every field is a number **[code]** |
| `NODE_REPORT_LOCAL` | MOOS |  | `HydroMAN_LAMSS.cpp` | Node reports for displays: `<name>_HM` (HydroMAN's solution) and `vehicle_gt` (the frontseat's) **[code]** |  |
| `publish.msg_name()` (built at run time) | MOOS |  | `HydroMAN_LAMSS.cpp` | Any variable HydroMAN asks to publish with `moos_publish` **[code]** | name built at run time |
| `HYDROMAN_IFS_X` | MOOS |  | `HydroMAN_LAMSS.cpp` | The frontseat's local x, as truth for simulated track updates **[code]** |  |
| `HYDROMAN_IFS_Y` | MOOS |  | `HydroMAN_LAMSS.cpp` | The frontseat's local y, as `HYDROMAN_IFS_X` **[code]** |  |
<!-- END GENERATED publishes -->

### Configuration

<!-- For Goby-config apps (GobyMOOSApp, Goby3): generated from the config proto (fields, types,
defaults, (goby.field).description) and the `-e` example. For CMOOSApp: generated from the
GetConfigurationParam / m_MissionReader calls. -->

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `actuator_id_main_propeller` | int | 21 |  | Actuator id of the propeller in the vehicle's HydroMAN model **[code]** |
| `hybrid_actuators` | `<id>:<rpm\|angle\|mass>[:<mode id>], ...` |  |  | A hybrid UUV's actuators in HydroMAN's model, which value of each to send, and the mode in which the model has it (all modes when omitted; HydroMAN reports an error for an actuator its model lacks in the current mode) **[code]** |
| `propelled_mode_id` | int | 1 |  | Mode id of the propelled mode in the model **[code]** |
| `glider_mode_id` | int | 2 |  | Mode id of the gliding mode in the model **[code]** |
| `hydroman_gateway_port` | int |  | yes | `iHydroMAN_Gateway`'s `tcp_port` **[code]** |
| `hydroman_gateway_ip` | IP address | 127.0.0.1 |  | `iHydroMAN_Gateway`'s address **[code]** |
| `LatOrigin` |  |  |  | global (mission file) |
| `LongOrigin` |  |  |  | global (mission file) |
<!-- END GENERATED config -->

Example (from `<app>.moos` / `<app> -e`):

```
ProcessConfig = iHydroMAN_LAMSS
{
   AppTick   = 4
   CommsTick = 4

   hydroman_gateway_port = 9608
   hydroman_gateway_ip = 127.0.0.1
   actuator_id_main_propeller = 21
}
```

### Files, devices and external programs

A TCP connection to `iHydroMAN_Gateway`, carrying `hydroman.interface.DataToHydroMAN` and
`DataFromHydroMAN` messages, base64-encoded, one per line **[code]**.

## Behaviour

On start-up it blocks until it has connected to the gateway, then registers for its inputs
**[code]**. Each `IFS_DATA_IN` sends IMU, GPS (with a fixed satellite count of 8 when locked, as
the frontseat gives none), depth (standard deviation 0.2 m) and altitude messages, and a propeller
message when the frontseat reports its thruster **[code]**. Each Iterate polls the connection,
reconnecting when it has dropped **[code]**. A solution from HydroMAN becomes `HYDROMAN_NAV_DATA`
in local coordinates from the mission's origin **[code]**. In `mbat hydroman`, Macrura dives to
15 m and holds its loiter with `NAV_*` from this solution alone **[test]**.

## Running it

The `hydroman_client` component (hydroman toolbox) launches it on a platform's main subsystem,
connected to the gateway of the subsystem that runs the `hydroman` component **[code]**.
`lamss mission test mbat hydroman --test-file mit/src/test/mission_mbat/hydroman.yml` exercises it,
and ctest runs that as `lamss_mit_mission_mbat_hydroman` when the hydroman toolbox is active
**[test]**.

## Known issues and open questions

- On start-up it waits for the gateway with no timeout, so it never starts if the gateway does not
  **[code]**.
- The altitude it puts in the solution is the frontseat's latest, not HydroMAN's **[code]**.
- A hybrid UUV's mode is sent only when `GLIDER_MODE` changes while the gateway is connected, so
  HydroMAN keeps its default mode until the helm first posts it **[code]**.
- HydroMAN's pHM_SensorFusion (at the commit lamss3 builds) aborts with newmat's `IndexException`
  when a `UTM_UPDATE` reaches it before its EKF is initialised, and a restart by supervisord can
  receive the `UTM_UPDATE` stored in the MOOSDB that early too **[test]**. pLamssMissionManager
  posts the mission's origin at start-up, which is why an unchanged origin is not sent; an origin
  that does change still exposes it if pHM_SensorFusion restarts later **[code]**.

## History

Ported from lamss-shared `src/moos/iHydroMAN_LAMSS` (history from 2022-03, Supun Randeni and
Henrik Schmidt) **[code]**. In the port: HydroMAN 3 only (the HydroMAN 2 actuator message and the
`is_hydroman3` switch are gone), Bluefin only (the hybrid glider's `GLIDER_MODE`, `ACTUATOR_DATA`
and actuator ids are gone, then restored as `hybrid_actuators` and the two mode ids for the
`spermwhale_hydroman` and `morpheus_hydroman` variants), the track update's covariance is computed without newmat, and the
track update proto is `lamss.hydroman.HydromanInternal` (was `lamss.hydroman.protobuf`) **[code]**.
