---
title: pControlEngine_Vlamss
toolbox: autonomy
kind: app
source: autonomy/src/bin/pControlEngine_Vlamss/
inferred_by: Claude
inferred_from: 5d20c0b
status: inferred
reviewed_by:
reviewed_on:
launched_by: [none yet]
---

# pControlEngine_Vlamss

!!! warning "Inferred by Claude"
    Written by Claude from the source at `5d20c0b`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

pControlEngine_Vlamss is the low-level autopilot of the LAMSS hybrid (propelled and gliding) UUV
**[guess]**: five PID loops (roll, heading, depth, pitch, speed) turn the helm's `DESIRED_*` and
the vehicle's attitude, depth and speed into "correctives" that it posts in `CONTROL_COMMAND`
**[code]**. pActuatorMap_HybridUUV maps those correctives to fins, thrusters, moving weights and
tanks, and uSimUnderseaVehicle_Vlamss (or the real vehicle) moves accordingly **[code]**. Gains
and limits are kept per vehicle mode (propelled and gliding) **[code]**.

## Interfaces

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `RAW_IMU_DATA` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` (goby `serialize_for_moos`) | `ControlEngine.cpp` | uncorrected attitude in `euler_angles` (deg) **[code]** | posted by uSimUnderseaVehicle_Vlamss **[code]**; ignored if any angle is NaN **[code]** |
| `CORRECT_IMU_OFFSET_ROLL` | MOOS | any | `ControlEngine.cpp` | take the current corrected roll as the roll offset **[code]** | writes `imu_config_file` **[code]** |
| `CORRECT_IMU_OFFSET_PITCH` | MOOS | any | `ControlEngine.cpp` | same for pitch **[code]** | as above |
| `CORRECT_IMU_OFFSET_HEADING` | MOOS | any | `ControlEngine.cpp` | same for heading **[code]** | as above |
| `RAW_DEPTH_DATA` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` (goby `serialize_for_moos`) | `ControlEngine.cpp` | depth in `adc_data.depth` (m) **[code]** | nothing posts it; uSimUnderseaVehicle_Vlamss posts `VECTORS_DEPTH_DATA` instead, and `NAV_DEPTH` also sets the depth **[code]** |
| `DESIRED_COURSE` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` (goby `serialize_for_moos`) | `ControlEngine.cpp` | desired heading, depth, speed, and pitch/roll in `desired_course` **[code]** | pitch only while pitch commands are in use, roll never (see open questions) **[code]**; no publisher in lamss or lamss-shared **[code]** |
| `UPDATE_PID_GAINS` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` (goby `serialize_for_moos`) | `ControlEngine.cpp` | new gains for one mode in `update_pid` (`*_ti` sets the integral limit) **[code]** | applies only to a mode already configured **[code]** |
| `NAV_SPEED` | MOOS | double | `ControlEngine.cpp` | current speed, m/s, for the speed loop **[code]** |  |
| `KILL_ACTUATORS` | MOOS | any | `ControlEngine.cpp` | force the speed corrective to 0 **[code]** | latched: nothing clears it **[code]** |
| `VEHICLE_MODE` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` (goby `serialize_for_moos`) | `ControlEngine.cpp` | `vehicle_mode`: the mode whose gains to use, and whether pitch commands are used **[code]** | posted by pActuatorMap_HybridUUV on `GLIDER_MODE` **[code]**; a new mode resets every integral **[code]** |
| `NAV_DEPTH` | MOOS | double | `ControlEngine.cpp` | current depth, m **[code]** | starts at 15000 m so that a missing depth sensor drives the vehicle up **[code]** (source comment) |
| `DESIRED_HEADING` | MOOS | double | `ControlEngine.cpp` | desired heading, deg **[code]** | a change resets that loop's error integral **[code]**; from pHelmIvP **[guess]** |
| `DESIRED_SPEED` | MOOS | double | `ControlEngine.cpp` | desired speed, m/s **[code]** | a change resets that loop's error integral **[code]** |
| `DESIRED_DEPTH` | MOOS | double | `ControlEngine.cpp` | desired depth, m **[code]** | a change resets that loop's error integral **[code]** |
| `DESIRED_GLIDESLOPE` | MOOS | double | `ControlEngine.cpp` | desired pitch, deg **[code]** | used only while the mode uses pitch commands **[code]**; from BHV_GlideSlopeSpeed's `glideslope` domain **[guess]** |
| `DESIRED_ROLL` | MOOS | double | `ControlEngine.cpp` | desired roll, deg **[code]** | ignored: roll commands are never enabled **[code]** |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `CONTROL_COMMAND` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` (goby `serialize_for_moos`) | `ControlEngine.cpp` | `control_cmd`: the five correctives, the desired course and the mode id **[code]** | every iteration **[code]**; read by pActuatorMap_HybridUUV **[code]** |
| `CORRECTED_IMU_DATA` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` (goby `serialize_for_moos`) | `ControlEngine.cpp` | attitude with the offsets and sign conventions applied **[code]** | on each `RAW_IMU_DATA` **[code]**; read by pActuatorMap_HybridUUV **[code]** |
| `VEHICLE_ROLL` | MOOS | double | `ControlEngine.cpp` | corrected roll, deg **[code]** | for debugging **[code]** (source comment) |
| `VEHICLE_PITCH` | MOOS | double | `ControlEngine.cpp` | corrected pitch, deg **[code]** | as above |
| `VEHICLE_HEADING` | MOOS | double | `ControlEngine.cpp` | corrected heading, deg, 0..360 **[code]** | as above |
| `PID_ROLL_ERROR` | MOOS | double | `ControlEngine.cpp` | loop error **[code]** | every iteration, like all `PID_*` **[code]** |
| `PID_CORRECTIVE_ROLL` | MOOS | double | `ControlEngine.cpp` | roll corrective, + rolls to starboard **[code]** |  |
| `PID_HEADING_ERROR` | MOOS | double | `ControlEngine.cpp` | heading error before wrapping to ±180 **[code]** |  |
| `PID_CORRECTIVE_HEADING` | MOOS | double | `ControlEngine.cpp` | heading corrective, + increases heading **[code]** |  |
| `PID_DEPTH_ERROR` | MOOS | double | `ControlEngine.cpp` | desired minus current depth, m **[code]** |  |
| `PID_CORRECTIVE_DEPTH` | MOOS | double | `ControlEngine.cpp` | depth corrective, not clipped **[code]** |  |
| `PID_DESIRED_PITCH` | MOOS | double | `ControlEngine.cpp` | pitch the pitch loop is steering to **[code]** | without pitch commands, `-PID_CORRECTIVE_DEPTH` clipped to the vehicle pitch limit **[code]** **[test]** |
| `PID_PITCH_ERROR` | MOOS | double | `ControlEngine.cpp` | loop error **[code]** |  |
| `PID_CORRECTIVE_PITCH` | MOOS | double | `ControlEngine.cpp` | pitch corrective, + pitches nose up **[code]** |  |
| `PID_SPEED_ERROR` | MOOS | double | `ControlEngine.cpp` | loop error **[code]** |  |
| `PID_CORRECTIVE_SPEED` | MOOS | double | `ControlEngine.cpp` | speed corrective (thrust, %) **[code]** |  |
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `imu_config_file` | path | none | no | file holding the IMU offsets as `roll=…`, `pitch=…`, `heading=…` lines; read at start, rewritten by `CORRECT_IMU_OFFSET_*` **[code]** |
| `imu_positive_roll_to_stbd` | bool | `true` | no | sign convention of the IMU's roll **[code]** |
| `imu_positive_pitch_nose_up` | bool | `true` | no | sign convention of the IMU's pitch **[code]** |
| `imu_positive_heading_clockwise` | bool | `true` | no | sign convention of the IMU's heading **[code]** |
| `desired_pitch_positive_nose_up` | bool | `true` | no | sign convention of `DESIRED_GLIDESLOPE` and `desired_pitch` **[code]** |
| `desired_roll_positive_to_stbd` | bool | `true` | no | sign convention of `DESIRED_ROLL` and `desired_roll` **[code]** |
<!-- END GENERATED config -->

The gains and limits are given per vehicle mode, as `ADD_<NAME>: mode_id=<id>, value=<v>` lines
(colon, not `=`; `mode_id` defaults to 0) **[code]**. The extractor does not see them:

| Parameter | Default | Meaning |
|---|---|---|
| `ADD_VEHICLE_PITCH_LIMIT` | `30` | largest pitch demand the depth loop may make, deg **[code]** |
| `ADD_ROLL_ACTUATOR_LIMIT` | `10` | clip on the roll corrective **[code]** |
| `ADD_HEADING_ACTUATOR_LIMIT` | `20` | clip on the heading corrective **[code]** |
| `ADD_PITCH_ACTUATOR_LIMIT` | `20` | clip on the pitch corrective **[code]** |
| `ADD_SPEED_ACTUATOR_MIN`, `ADD_SPEED_ACTUATOR_MAX` | `0`, `100` | clip on the speed corrective **[code]** |
| `ADD_{ROLL,HEADING,DEPTH,PITCH,SPEED}_{P,I,D}_GAIN` | `0` | loop gains **[code]** |
| `ADD_{ROLL,HEADING,DEPTH,PITCH,SPEED}_MAX_INTEGRAL` | none (uninitialised) | clip on the loop's error integral **[code]** |

A mode exists once one of its `ADD_*` lines is read; a mode with no lines has every gain 0 **[code]**.

Example (from `pControlEngine.moos`, trimmed; its `ProcessConfig = pControlEngineV2` predates the
app's name):

```
ProcessConfig = pControlEngine_Vlamss
{
   AppTick   = 10
   CommsTick = 10

   imu_config_file= ../data/BBBlue_imu_orientation.txt
   imu_positive_pitch_nose_up     = false

   ADD_VEHICLE_PITCH_LIMIT: mode_id=0, value=20
   ADD_DEPTH_P_GAIN: mode_id=0, value=30
   ADD_DEPTH_D_GAIN: mode_id=0, value=6
   ADD_DEPTH_MAX_INTEGRAL: mode_id=0, value=3
   ADD_PITCH_P_GAIN: mode_id=0, value=0.5
   ADD_PITCH_D_GAIN: mode_id=0, value=0.3
   ADD_PITCH_MAX_INTEGRAL: mode_id=0, value=5
}
```

### Files, devices and external programs

- `imu_config_file`: read at start-up for the IMU offsets; truncated and rewritten with the current
  attitude on each `CORRECT_IMU_OFFSET_*` **[code]**. If it cannot be opened at start, offsets are
  never written **[code]**.

## Behaviour

On each `RAW_IMU_DATA` it removes the configured offsets, applies the sign conventions, wraps
heading into 0..360, and posts `CORRECTED_IMU_DATA` and `VEHICLE_ROLL`/`_PITCH`/`_HEADING`
**[code]**.

Each iteration (`AppTick`) **[code]**:

```mermaid
flowchart LR
  dd[desired depth] --> depth[depth PID]
  depth -- "-corrective, clipped to the pitch limit<br/>(unless the mode uses pitch commands)" --> dp[desired pitch]
  gs[DESIRED_GLIDESLOPE] -. pitch commands .-> dp
  dp --> pitch[pitch PID] --> cp[corrective pitch]
  dh[desired heading] --> hdg[heading PID] --> ch[corrective heading]
  dr[desired roll, never set] --> roll[roll PID] --> cr[corrective roll]
  ds[desired speed] --> spd[speed PID] --> cs[corrective speed]
  cp & ch & cr & cs --> cc[CONTROL_COMMAND]
```

- It picks the gains of the current mode (`VEHICLE_MODE`, starting at mode 1) **[code]**.
- Each loop: error = desired - current; the error is summed each iteration (not scaled by time)
  and the sum clipped to ±max integral; the derivative is the difference from the previous
  iteration's error; the sum P + I + D is clipped to the mode's actuator limit **[code]**.
- The heading error is wrapped to ±180° before use **[code]**.
- Depth is a cascade: without pitch commands, the negated depth corrective becomes the desired
  pitch, clipped to `ADD_VEHICLE_PITCH_LIMIT`, and the pitch loop steers to it **[code]** **[test]**.
  With pitch commands (gliding mode), `DESIRED_GLIDESLOPE` is the desired pitch and the depth loop
  is computed but unused **[code]**.
- `KILL_ACTUATORS` forces the speed corrective to 0 after the loops **[code]**.
- It posts all `PID_*` values and `CONTROL_COMMAND` **[code]**, and prints the depth and pitch
  errors and correctives to stdout **[code]**.
- A change of any desired value resets that loop's error integral; a change of mode resets all of
  them **[code]**.

## Running it

- No lamss3 mission component launches it yet. In missions-lamss, the `auv` community's
  `pControlEngine_Vlamss.plug` runs it for the `hybrid_uuv` vehicles **[code]**.
- Standalone: `pControlEngine_Vlamss <file>.moos --alias=pControlEngine_Vlamss` with a MOOSDB
  **[test]**. Without `--alias` (or a second argument) the MOOS name is `argv[0]` as typed
  **[code]**. `-e`, `-h`, `-i` and `-v` print an example, help, interface and version **[code]**;
  the `-e` and `-i` texts are template left-overs (see below).
- Tested by `lamss_autonomy_moos_smoke`: with depth gains for mode 1 and a large depth error, it
  checks that `PID_DESIRED_PITCH` is clipped to the configured 20° and that `CONTROL_COMMAND`
  carries `corrective_pitch` **[test]**.

## Known issues and open questions

- `m_use_roll_cmds` is never set true, so `DESIRED_ROLL` and `desired_roll` are always ignored
  **[code]**, and the roll loop steers to a desired roll that is never set (next item). Is roll
  control by command wanted, or should the desired roll be 0?
- The `POSE` structs have no initial values: the desired values until their input arrives, the
  current speed and attitude until the first `NAV_SPEED`/`RAW_IMU_DATA`, and the IMU offsets when
  no `imu_config_file` is read are indeterminate **[code]**.
- `*_MAX_INTEGRAL` has no default, so a mode configured without it clips the integral with an
  indeterminate value **[code]**.
- The integral and derivative ignore the time step, so the I and D gains depend on `AppTick`
  **[code]**.
- `KILL_ACTUATORS` is latched until the app restarts **[code]**.
- In the configuration loop the `imu_*` keys are tested with separate `if`s, so a key such as
  `imu_config_file` also runs the `desired_roll_positive_to_stbd`/`ADD_*` chain; it is harmless
  as none matches **[code]**.
- `UPDATE_PID_GAINS` for an unconfigured mode is silently dropped **[code]**.
- The AppCast report (`buildReport`), the `-e` example and the `-i` interface are template
  left-overs (Alpha/Bravo table, `NODE_MESSAGE`) **[code]**. `Iterate()` never posts the
  AppCast **[code]**.
- No app in lamss or lamss-shared posts `DESIRED_COURSE` or `UPDATE_PID_GAINS` **[code]**; were they
  for a topside tuning tool?

## History

- From GobySoft/lamss-shared `src/moos/SRToolbox/pControlEngine_Vlamss/` (imported at lamss-shared
  043f556) **[code]**. Its banner dates it to 2022-01-18 (Supun Randeni) **[code]**; the clone the
  port was made from is shallow at 2022-11-02, so its history starts there with "Using NAV_DEPTH
  instead of VEHICLE_DEPTH message" and has one later change, "Default vehicle mode id is 1".
- lamss3 port: builds with `lamss_add_app(... MOOS ...)` against `lamss_autonomy_protobuf`, whose
  `hybrid_uuv_frontseat.proto` is now `package lamss.autonomy.hybrid_uuv`; banners replaced by
  copyright and SPDX headers; formatted with clang-format; `-Wall -Wextra` fixes (unnamed unused
  parameters, `static_cast<int>` in loop bounds). Behaviour unchanged **[code]**.

