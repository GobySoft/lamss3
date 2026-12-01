---
title: pFrontSeatData
toolbox: autonomy
kind: goby-moos-app
source: autonomy/src/bin/pFrontSeatData/
inferred_by: Claude
inferred_from: 5d20c0b
status: inferred
reviewed_by:
reviewed_on:
launched_by: [none yet]
---

# pFrontSeatData

!!! warning "Inferred by Claude"
    Written by Claude from the source at `5d20c0b`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

pFrontSeatData turns the state of a simulated frontseat (`FRONTSEAT_*`, as uMVS_Bluefin posts it
with `OutputPrefix=FRONTSEAT_`) into the `NAV_*` variables the backseat uses, and computes the
vehicle's altitude from `BATHY_Z` **[code]**. It also keeps the local UTM origin near the vehicle,
moving it when the vehicle has gone more than `min_utm_offset_meters` from it **[code]**, which
keeps local coordinates small on long transits **[guess]**. It was written for the hybrid vehicle
missions alongside iLamssFrontSeat **[guess]** (they were added in the same commit).

## Interfaces

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `FRONTSEAT_LATITUDE` | MOOS | double | `handle_fs_latitude` | vehicle latitude, decimal degrees **[code]** | with `FRONTSEAT_LONGITUDE` in the same tick, gives `NAV_X`/`NAV_Y` **[code]**; posted by uMVS_Bluefin (`OutputPrefix=FRONTSEAT_`) **[test]** |
| `FRONTSEAT_LONGITUDE` | MOOS | double | `handle_fs_longitude` | vehicle longitude, decimal degrees **[code]** | as above |
| `FRONTSEAT_Z` | MOOS | double | `handle_fs_republish` | vehicle z, m, negative down **[code]** | republished as `NAV_Z`; `-FRONTSEAT_Z` is the depth when no `FRONTSEAT_DEPTH` came in the tick **[code]** |
| `FRONTSEAT_DEPTH` | MOOS | double | `handle_fs_republish` | vehicle depth, m **[code]** | republished as `NAV_DEPTH` **[code]** |
| `FRONTSEAT_SPEED` | MOOS | double | `handle_fs_republish` | frontseat state from the vehicle model **[code]** | republished as `NAV_SPEED` **[code]** |
| `FRONTSEAT_HEADING` | MOOS | double | `handle_fs_republish` | frontseat state from the vehicle model **[code]** | republished as `NAV_HEADING` **[code]** |
| `FRONTSEAT_YAW` | MOOS | double | `handle_fs_republish` | frontseat state from the vehicle model **[code]** | republished as `NAV_YAW` **[code]** |
| `FRONTSEAT_PITCH` | MOOS | double | `handle_fs_republish` | frontseat state from the vehicle model **[code]** | republished as `NAV_PITCH` **[code]** |
| `FRONTSEAT_ROLL` | MOOS | double | `handle_fs_republish` | frontseat state from the vehicle model **[code]** | republished as `NAV_ROLL` **[code]** |
| `BATHY_Z` | MOOS | double | `handle_bathy_z` | seabed z under the vehicle, m, negative down **[code]** | no altitude is posted until one arrives **[code]**; from a bathymetry simulator such as iNoaaBathy **[guess]** |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `LAT_ORIGIN` | MOOS | double | `pFrontSeatData.cpp` | latitude of the local UTM origin **[code]** | the configured origin once at start, then the vehicle position whenever the origin moves **[code]** |
| `LONG_ORIGIN` | MOOS | double | `pFrontSeatData.cpp` | longitude of the local UTM origin **[code]** | as above |
| `ACTUAL_ALTITUDE` | MOOS | double | `pFrontSeatData.cpp` | `-depth - BATHY_Z`, m **[code]** | iBackSeatServer also posts this variable **[test]** |
| `FRONTSEAT_ALTITUDE` | MOOS | double | `pFrontSeatData.cpp` | altitude as a DVL would report it: 0 outside `dvl_min_range`..`dvl_max_range` when `simulate_dvl_range` **[code]** | a DVL bottom-lock model for the simulated frontseat **[guess]** |
| `key` (built at run time) | MOOS | double | `pFrontSeatData.cpp` | `NAV_<suffix>` for every `FRONTSEAT_<suffix>` above (Z, DEPTH, SPEED, HEADING, YAW, PITCH, ROLL) received in the tick **[code]** | for pMarinePID and other NAV_* consumers **[code]** (source comment) |
| `NAV_X` | MOOS | double | `pFrontSeatData.cpp` | local x, m, from the position and the current origin **[code]** |  |
| `NAV_Y` | MOOS | double | `pFrontSeatData.cpp` | local y, m **[code]** |  |
| `TRUE_X` | MOOS | double | `pFrontSeatData.cpp` | same as `NAV_X` **[code]** | for legacy apps such as uSimGPS **[code]** (source comment); uMVS_Bluefin also posts it **[test]** |
| `TRUE_Y` | MOOS | double | `pFrontSeatData.cpp` | same as `NAV_Y` **[code]** |  |
| `TRUE_Z` | MOOS | double | `pFrontSeatData.cpp` | meant to be `FRONTSEAT_Z` **[code]** | never posted, see open questions **[code]** |
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `common` | GobyMOOSAppConfig |  | no | Configuration common to all Goby MOOS applications; `lat_origin`/`lon_origin` (or the MOOS globals `LatOrigin`/`LongOrigin`) give the starting UTM origin **[code]** |
| `min_utm_offset_meters` | double | `3000` | no | move the origin to the vehicle when it is farther than this from the origin **[code]** |
| `min_update_interval_seconds` | double | `30` | no | how often the distance from the origin is checked, s **[code]** |
| `simulate_dvl_range` | bool | `true` | no | zero `FRONTSEAT_ALTITUDE` outside the DVL's range **[code]** |
| `dvl_max_range` | double | `420` | no | largest altitude a DVL reports, m **[code]** |
| `dvl_min_range` | double | `5` | no | smallest altitude a DVL reports, m **[code]** |
<!-- END GENERATED config -->

Example (the configuration the `lamss_autonomy_moos_smoke` test uses; `pFrontSeatData -e` prints
every field):

```
ProcessConfig = pFrontSeatData
{
  common { app_tick: 4 comm_tick: 10 log: false }
  min_utm_offset_meters: 3000
  min_update_interval_seconds: 30
  simulate_dvl_range: true
  dvl_max_range: 420
  dvl_min_range: 5
}
```

### Files, devices and external programs

None **[code]**.

## Behaviour

Each `loop()` (`common.app_tick`) **[code]**:

1. On the first loop, it posts the configured origin as `LAT_ORIGIN`/`LONG_ORIGIN`.
2. If a depth is known (`FRONTSEAT_DEPTH`, else `-FRONTSEAT_Z`, from this tick) and a `BATHY_Z`
   has ever arrived, it posts `ACTUAL_ALTITUDE = -depth - BATHY_Z` and `FRONTSEAT_ALTITUDE`, the
   same value or 0 when `simulate_dvl_range` is set and it is out of the DVL's range.
3. It republishes each `FRONTSEAT_<suffix>` received since the last loop as `NAV_<suffix>`, then
   forgets them.
4. If both `FRONTSEAT_LATITUDE` and `FRONTSEAT_LONGITUDE` arrived since the last loop, it converts
   them to local x/y with the current origin. Every `min_update_interval_seconds` it checks the
   distance from the origin; beyond `min_utm_offset_meters` it moves the origin to the vehicle
   (so x/y become 0) and posts the new `LAT_ORIGIN`/`LONG_ORIGIN`. It then posts `NAV_X`/`NAV_Y`
   and `TRUE_X`/`TRUE_Y`.

Values are only republished in a tick in which they arrived; nothing is held over **[code]**. The
apps that follow `LAT_ORIGIN`/`LONG_ORIGIN` (for example uSimUnderseaVehicle_Vlamss, which
subscribes to them) must move their own origin at the same time **[guess]**.

## Running it

- No lamss3 mission component launches it yet. In missions-lamss, the `auv` community's
  `pFrontSeatData.plug` runs it with `app_tick: 20` and the DVL range from the mission **[code]**.
- Standalone: a MOOSDB, a frontseat simulator posting `FRONTSEAT_*` (uMVS_Bluefin with
  `OutputPrefix=FRONTSEAT_`), and `pFrontSeatData pFrontSeatData.moos` **[test]**. `-e` prints an
  example configuration **[test]**.
- Tested by `lamss_autonomy_moos_smoke`: with uMVS_Bluefin running and `BATHY_Z=-100`, it checks
  that `ACTUAL_ALTITUDE`, `TRUE_X` and `NAV_PITCH` appear **[test]**.

## Known issues and open questions

- `TRUE_Z` is never posted: the `republish_` map that holds `FRONTSEAT_Z` is cleared before the
  `TRUE_Z` lookup at the end of `loop()` **[code]**. Was `TRUE_Z` meant to be posted?
- `NAV_X`/`NAV_Y` need both coordinates in the same tick; if they arrive in different ticks, the
  position is not updated until they line up **[code]**.
- When the origin moves, `NAV_X`/`NAV_Y` jump to 0 **[code]**. Behaviors holding local waypoints
  would need re-planning; how did the hybrid missions handle it? **[guess]**
- In a community that also runs iBackSeatServer or uMVS_Bluefin, `ACTUAL_ALTITUDE` and `TRUE_X`
  have two writers **[test]**.
- `bathy_z_not_present = 99999` is a sentinel value; a real `BATHY_Z` of 99999 would be ignored
  **[code]**.

## History

- From GobySoft/lamss `src/moos/pFrontSeatData/` (imported at lamss 3186a63) **[code]**. One commit,
  2023-05-30 (Henrik Schmidt), "Added MOOS frontseat interface iLamssFrontSeat", which added it
  together with iLamssFrontSeat.
- lamss3 port: builds with `lamss_add_app(... MOOS PROTOS ...)`; the configuration message moved
  into `package lamss.autonomy`; copyright and SPDX headers added; formatted with clang-format.
  Behaviour unchanged **[code]**.

