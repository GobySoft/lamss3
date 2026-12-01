---
title: iLamssFrontSeat
toolbox: autonomy
kind: goby-moos-app
source: autonomy/src/bin/iLamssFrontSeat/
inferred_by: Claude
inferred_from: 2eaa600
status: inferred
reviewed_by:
reviewed_on:
launched_by: [none yet]
---

# iLamssFrontSeat

!!! warning "Inferred by Claude"
    Written by Claude from the source at `2eaa600`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

iLamssFrontSeat stands in for goby's frontseat interface (`iFrontSeat`) when the frontseat is a
MOOS simulator rather than a vehicle: it turns the simulator's `FRONTSEAT_*` variables into the
`IFS_DATA_IN` and `IFS_NODE_STATUS` messages, and the Bluefin Huxley NMEA in `IFS_RAW_IN`, that
`iFrontSeat` would post **[code]** **[guess]**. It was written with pFrontSeatData for the hybrid
vehicle missions, whose simulators (uMVS_Bluefin, uSimUnderseaVehicle_Vlamss) post `FRONTSEAT_*`
**[guess]**.

## Interfaces

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `LAT_ORIGIN` | MOOS | double | `handle_origin` | new UTM origin latitude **[code]** | applied once both arrive **[code]**; from pFrontSeatData **[code]** |
| `LONG_ORIGIN` | MOOS | double | `handle_origin` | new UTM origin longitude **[code]** | as above |
| `FRONTSEAT_LATITUDE` | MOOS | double | `handle_frontseat` | latitude, deg **[code]** | posted by uMVS_Bluefin or uSimUnderseaVehicle_Vlamss with the `FRONTSEAT_` prefix **[code]** **[test]** |
| `FRONTSEAT_LONGITUDE` | MOOS | double | `handle_frontseat` | longitude, deg **[code]** | as above |
| `FRONTSEAT_DEPTH` | MOOS | double | `handle_frontseat` | depth, m **[code]** | as above |
| `FRONTSEAT_YAW` | MOOS | double | `handle_frontseat` | yaw, rad; heading = -yaw **[code]** | as above |
| `FRONTSEAT_PITCH` | MOOS | double | `handle_frontseat` | pitch, rad **[code]** | as above |
| `FRONTSEAT_ROLL` | MOOS | double | `handle_frontseat` | roll, rad **[code]** | as above |
| `FRONTSEAT_SPEED` | MOOS | double | `handle_frontseat` | speed, m/s **[code]** | as above |
| `FRONTSEAT_ALTITUDE` | MOOS | double | `handle_frontseat` | altitude, m **[code]** | from pFrontSeatData **[code]** **[test]**; nothing is posted until it has arrived **[code]** |
| `FRONTSEAT_DVL_U` | MOOS | double | `handle_dvl` | DVL velocity **[code]** | with `_V` and `_W`, becomes a `$BFDVL` **[code]**; from uSimDVL **[code]** (source comment) |
| `FRONTSEAT_DVL_V` | MOOS | double | `handle_dvl` | DVL velocity **[code]** | as above |
| `FRONTSEAT_DVL_W` | MOOS | double | `handle_dvl` | DVL velocity **[code]** | as above |
| `FRONTSEAT_RPM` | MOOS | double | `handle_rpm` | propeller speed **[code]** | becomes a `$BFRVL` at once **[code]** |
| `FRONTSEAT_GPS_UPDATE_RECEIVED` | MOOS | any | `handle_gps_update` | a GPS fix arrived **[code]** | for 2 s afterwards the position is marked as a GPS fix **[code]** |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `IFS_RAW_IN` | MOOS | string: `@PB[goby.middleware.frontseat.protobuf.Raw] raw: "…" description: "…"` | `iLamssFrontSeat.cpp` | Bluefin Huxley sentences as a Bluefin frontseat would send them: `$BFNVG` and `$BFNVR` each loop with new data, `$BFDVL`, `$BFRVL` **[code]** **[test]** | for iFrontSeat-style consumers of raw frontseat data **[guess]** |
| `IFS_DATA_IN` | MOOS | string: `goby.middleware.frontseat.protobuf.InterfaceData` (goby `serialize_for_moos`) | `iLamssFrontSeat.cpp` | `node_status`: position (global and local), depth, altitude, speed, attitude and rates **[code]** **[test]** | what goby's frontseat interface posts **[guess]**; read by the backseat in place of iFrontSeat **[guess]** |
| `IFS_NODE_STATUS` | MOOS | string: `goby.middleware.frontseat.protobuf.NodeStatus` | `iLamssFrontSeat.cpp` | the same `NodeStatus`, named after the community **[code]** **[test]** |  |
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `common` | GobyMOOSAppConfig |  | no | Configuration common to all Goby MOOS applications; `community` (the MOOS `Community` global) names the vehicle in `NodeStatus`, and `lat_origin`/`lon_origin` give the starting UTM origin **[code]** |
<!-- END GENERATED config -->

Example (the configuration the `lamss_autonomy_moos_smoke` test uses):

```
ProcessConfig = iLamssFrontSeat
{
  common { app_tick: 4 comm_tick: 10 log: false }
}
```

### Files, devices and external programs

None **[code]**.

## Behaviour

- `FRONTSEAT_RPM` is sent on as a `$BFRVL` sentence at once **[code]**.
- Each `loop()` (`common.app_tick`) **[code]**:
    1. With all three `FRONTSEAT_DVL_*` since the last `$BFDVL`, it sends a `$BFDVL` (temperature
       fixed at 15.0).
    2. With both `LAT_ORIGIN` and `LONG_ORIGIN` since the last change, it moves its UTM origin.
    3. Once all eight navigation inputs have arrived at least once, and one of them has changed
       since the last loop, it builds a `NodeStatus`: name from `common.community`, type AUV,
       time from the clock's time of day, latitude/longitude, local x/y from its origin, depth,
       altitude, speed over ground, heading (= -yaw), pitch and roll in degrees, and their rates
       from the previous loop's values. The position source is GPS for 2 s after
       `FRONTSEAT_GPS_UPDATE_RECEIVED`. It posts it as `IFS_DATA_IN` and `IFS_NODE_STATUS`, then
       sends `$BFNVG` (position, depth, altitude, heading, pitch) and `$BFNVR` (velocities from
       speed, yaw and pitch, and rates) in `IFS_RAW_IN` **[test]**.
- The latest value of each input is kept; nothing expires **[code]**.

## Running it

- No lamss3 mission component launches it yet. In missions-lamss, the `auv` community's
  `iLamssFrontSeat.plug` runs it **[code]**.
- Standalone: a MOOSDB, a simulator posting `FRONTSEAT_*`, pFrontSeatData (for
  `FRONTSEAT_ALTITUDE`, which needs `BATHY_Z`), and `iLamssFrontSeat iLamssFrontSeat.moos`
  **[test]**. `-e` prints an example configuration **[test]**.
- Tested by `lamss_autonomy_moos_smoke`: with uMVS_Bluefin and pFrontSeatData running, it checks
  that `IFS_NODE_STATUS` is named `smoke` (the community), that `IFS_DATA_IN` carries a
  `node_status`, and that `IFS_RAW_IN` carries a `$BFNVG` **[test]**.

## Known issues and open questions

- `gen_NMEAchecksum` returns `0` (a null `const char*` turned into a `std::string`, which is
  undefined behaviour) when the sentence has no `$` or `*` **[code]**; every caller passes both.
- `asDegrees` uses π = 3.14159 **[code]**.
- The heading rate does not unwrap across ±180°, so it spikes when the heading wraps **[code]**.
- `$BFNVG` and `$BFNVR` carry fixed `0`, `1` and `0.0` fields between the computed ones
  **[code]**; they look like roll and roll rate, which the simulators do provide **[guess]**.
- The latitude padding uses two separate `if`s, so a latitude under 1° gets one leading zero too
  many **[code]**.
- It prints `nmea_lon` to stdout every loop **[code]**.
- The Bluefin-specific `IFS_DATA_IN` parts (thruster, DVL) are commented out to avoid Goby's
  Bluefin library **[code]**; is that still wanted?

## History

- From GobySoft/lamss `src/moos/iLamssFrontSeat/` (imported at lamss 3186a63) **[code]**. One
  commit, 2023-05-30 (Henrik Schmidt), "Added MOOS frontseat interface iLamssFrontSeat", which also
  added pFrontSeatData. The Huxley helpers (`SecondsSinceMidnight`, `gen_NMEAchecksum`, after
  Andrew Patrikalakis's `VerifyChecksum`) are shared with iBackSeatServer **[code]**.
- lamss3 port: builds with `lamss_add_app(... MOOS PROTOS ...)`; the configuration message moved
  into `package lamss.autonomy`; copyright and SPDX headers added and an e-mail address dropped
  from a comment; includes what it uses; the constructor's initialiser list follows member order.
  One behaviour change: the `NodeStatus` name was hard-coded as `mantaray` and is now
  `common.community` **[code]**.

