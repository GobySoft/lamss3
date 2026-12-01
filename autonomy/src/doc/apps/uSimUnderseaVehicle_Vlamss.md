---
title: uSimUnderseaVehicle_Vlamss
toolbox: autonomy
kind: app
source: autonomy/src/bin/uSimUnderseaVehicle_Vlamss/
inferred_by: Claude
inferred_from: 2eaa600
status: inferred
reviewed_by:
reviewed_on:
launched_by: [none yet]
---

# uSimUnderseaVehicle_Vlamss

!!! warning "Inferred by Claude"
    Written by Claude from the source at `2eaa600`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

uSimUnderseaVehicle_Vlamss is a six-degree-of-freedom simulator of the LAMSS hybrid UUV, a
propelled vehicle that can also glide **[guess]**. From a hull-form description and a list of
actuators (control surfaces, thrusters, buoyancy engines, moving weights, actuated hull sections)
it computes hydrodynamic coefficients, then integrates the vehicle's motion under the actuator
commands in `ACTUATOR_DATA` from pActuatorMap_HybridUUV, with water currents, near-surface
buoyancy and grounding on a flat seabed **[code]**. It posts the vehicle's state the way
uMVS_Bluefin does (`FRONTSEAT_*`), so pFrontSeatData and iLamssFrontSeat can serve it to the
backseat, and its attitude as `RAW_IMU_DATA` for pControlEngine_Vlamss **[code]**. It is the
hybrid counterpart of uMVS_Bluefin **[guess]**.

## Interfaces

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `ACTUATOR_DATA` | MOOS | string: `lamss.autonomy.hybrid_uuv.Sim` (goby `serialize_for_moos`) | `SimUnderseaVehicle.cpp` | actuator commands in `act_data.actuator2`, matched to configured actuators by `actuator_id` = `index` **[code]** | only for this `platform_id` **[code]**; posted by pActuatorMap_HybridUUV **[code]** **[test]** |
| `VECTORS_CURRENT_RESPONSE` | MOOS | string: `lamss.autonomy.hybrid_uuv.Sim` (goby `serialize_for_moos`) | `SimUnderseaVehicle.cpp` | water current, `current_response.ref_current_xdot`/`_ydot` (m/s, east/north) **[code]** | the depth terms are ignored **[code]**; no publisher in lamss or lamss-shared **[code]** |
| `LAT_ORIGIN` | MOOS | double | `SimUnderseaVehicle.cpp` | new UTM origin latitude **[code]** | the vehicle's x/y are re-expressed in the new origin **[code]**; posted by pFrontSeatData **[code]** |
| `LONG_ORIGIN` | MOOS | double | `SimUnderseaVehicle.cpp` | new UTM origin longitude **[code]** | as above; see open questions |
| `CURRENT_X` | MOOS | double | `SimUnderseaVehicle.cpp` | water current, east, m/s **[code]** | ignored if NaN **[code]** |
| `CURRENT_Y` | MOOS | double | `SimUnderseaVehicle.cpp` | water current, north, m/s **[code]** | ignored if NaN **[code]** |
| `BATHY_Z` | MOOS | double | `SimUnderseaVehicle.cpp` | seabed z under the vehicle, m, negative down **[code]** | the seabed is taken as flat at that depth, for grounding **[code]** |
| `SIM_RESET_X` | MOOS | double | `SimUnderseaVehicle.cpp` | set x, m **[code]** | ignored if NaN **[code]** |
| `SIM_RESET_Y` | MOOS | double | `SimUnderseaVehicle.cpp` | set y, m **[code]** | ignored if NaN **[code]** |
| `SIM_RESET_DEPTH` | MOOS | double | `SimUnderseaVehicle.cpp` | set depth, m **[code]** | ignored if NaN **[code]** |
| `SIM_RESET_U` | MOOS | double | `SimUnderseaVehicle.cpp` | set surge velocity, m/s **[code]** | ignored if NaN **[code]** |
| `SIM_RESET_V` | MOOS | double | `SimUnderseaVehicle.cpp` | set sway velocity, m/s **[code]** | ignored if NaN **[code]** |
| `SIM_RESET_W` | MOOS | double | `SimUnderseaVehicle.cpp` | set heave velocity, m/s **[code]** | ignored if NaN **[code]** |
| `SIM_RESET_ROLL` | MOOS | double | `SimUnderseaVehicle.cpp` | set roll, deg **[code]** | ignored if NaN **[code]** |
| `SIM_RESET_PITCH` | MOOS | double | `SimUnderseaVehicle.cpp` | set pitch, deg **[code]** | ignored if NaN **[code]** |
| `SIM_RESET_HEADING` | MOOS | double | `SimUnderseaVehicle.cpp` | set heading; taken as radians, though the source comment says degrees **[code]** | see open questions |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `ACTUATOR_STATUS` | MOOS | string: `lamss.autonomy.hybrid_uuv.Sim` (goby `serialize_for_moos`) | `SimUnderseaVehicle.cpp` | current position of each commanded actuator (rpm, angle, mass, ...) **[code]** **[test]** | on each `ACTUATOR_DATA`, for monitoring the tanks **[code]**; `platform_id` is always 1 **[code]** |
| `NODE_REPORT` | MOOS | string: `NAME=platform <id>,TYPE=uuv,TIME=…,X=…,Y=…,SPD=…,DEP=…,HDG=…,LENGTH=…` | `SimUnderseaVehicle.cpp` | ground truth for displays **[code]** | every iteration **[code]** |
| `RAW_IMU_DATA` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` `euler_angles` (deg) | `SimUnderseaVehicle.cpp` | true attitude as an IMU would report it **[code]** **[test]** | read by pControlEngine_Vlamss **[code]**; the source calls it a temporary place for it **[code]** (commit message) |
| `VECTORS_DEPTH_DATA` | MOOS | string: `lamss.autonomy.hybrid_uuv.Sim` (goby `serialize_for_moos`) | `SimUnderseaVehicle.cpp` | true depth in `depth_data` **[code]** | nothing in lamss3 reads it; pControlEngine_Vlamss expects `RAW_DEPTH_DATA` **[code]** |
| `VECTORS_GROUNDTRUTH` | MOOS | string: `lamss.autonomy.hybrid_uuv.Sim` (goby `serialize_for_moos`) | `SimUnderseaVehicle.cpp` | full ground truth in `node_report`: position, attitude, velocities and accelerations **[code]** | only when x/y convert to latitude/longitude **[code]** |
| `m_legacy_prefix + "X"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>X`: x, m **[code]** | `<prefix>` = `umvs_bluefin_legacy_output_prefix`, `FRONTSEAT_` by default **[code]** |
| `m_legacy_prefix + "Y"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>Y`: y, m **[code]** | as above |
| `m_legacy_prefix + "LATITUDE"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>LATITUDE`: latitude **[code]** | as above |
| `m_legacy_prefix + "LONGITUDE"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>LONGITUDE`: longitude **[code]** | as above |
| `m_legacy_prefix + "Z"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>Z`: -depth, m **[code]** | as above |
| `m_legacy_prefix + "TOW_POS_X"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>TOW_POS_X`: same as x **[code]** | as above |
| `m_legacy_prefix + "TOW_POS_Y"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>TOW_POS_Y`: same as y **[code]** | as above |
| `m_legacy_prefix + "TOW_POS_Z"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>TOW_POS_Z`: same as z **[code]** | as above |
| `m_legacy_prefix + "YAW"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>YAW`: yaw, rad, as uMVS_Bluefin posts it **[code]** | as above |
| `m_legacy_prefix + "YAW_RATE"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>YAW_RATE`: minus the yaw acceleration `rdot` (see open questions) **[code]** | as above |
| `m_legacy_prefix + "DEPTH"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>DEPTH`: depth, m **[code]** | as above |
| `m_legacy_prefix + "SPEED"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>SPEED`: surge velocity u, m/s **[code]** | as above |
| `m_legacy_prefix + "HEADING"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>HEADING`: heading, deg **[code]** | as above |
| `m_legacy_prefix + "BODY_VEL_Y"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>BODY_VEL_Y`: surge u, m/s **[code]** | as above |
| `m_legacy_prefix + "BODY_VEL_X"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>BODY_VEL_X`: -v (sway, positive to port), m/s **[code]** | as above |
| `m_legacy_prefix + "BODY_VEL_Z"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>BODY_VEL_Z`: -w (heave, positive up), m/s **[code]** | as above |
| `m_legacy_prefix + "PITCH"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>PITCH`: pitch, rad **[code]** | as above |
| `m_legacy_prefix + "PITCH_RATE"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>PITCH_RATE`: pitch rate q, rad/s **[code]** | as above |
| `m_legacy_prefix + "ROLL"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>ROLL`: roll, rad **[code]** | as above |
| `m_legacy_prefix + "TOW_VEL_X"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>TOW_VEL_X`: -v, m/s **[code]** | as above |
| `m_legacy_prefix + "TOW_VEL_Y"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>TOW_VEL_Y`: u, m/s **[code]** | as above |
| `m_legacy_prefix + "TOW_VEL_Z"` (built at run time) | MOOS | double | `SimUnderseaVehicle.cpp` | `<prefix>TOW_VEL_Z`: -w, m/s **[code]** | as above |
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `MOOSTimeWarp` | double | `1` | no | MOOS global; the 5 s start-up period is multiplied by it **[code]** |
| `LatOrigin` | double | none | yes | MOOS global; local UTM origin **[code]** |
| `LongOrigin` | double | none | yes | MOOS global; local UTM origin **[code]** |
| `is_cray` | bool | `true` | no | read but not used **[code]** |
| `platform_id` | unsigned | `1` | no | `platform_id` of the `ACTUATOR_DATA` and `VECTORS_CURRENT_RESPONSE` it accepts, and of what it posts **[code]** |
| `water_density` | double, kg/m³ | `1000` | no | water density **[code]** |
| `ground_restitution_coefficient` | double | `0.5` | no | how much vertical velocity a grounding returns **[code]** |
| `normal_thread_frequency` | double, Hz | `100` | no | integration rate after start-up **[code]** |
| `startup_thread_frequency` | double, Hz | `10000` | no | integration rate during start-up, while the pose is held **[code]** |
| `log_path` | directory | empty | no | directory of the hydrodynamic summary file; empty means `/` **[code]** |
| `log_name` | string | `LOG_uVECTORSUnderseaVehicle_hydro_summary` | no | name of that file, without `.txt` **[code]** |
| `plot_name` | string | `LOG_uVECTORSUnderseaVehicle_veh_config` | no | for the vehicle sketch, which is disabled **[code]** |
| `vehicle_name` | string | `NONAME` | no | read but not used **[code]** |
| `log_name__time_sufix` | bool | `true` | no | append a time stamp to the summary file name **[code]** |
| `umvs_bluefin_legacy_output_prefix` | string | `FRONTSEAT_` | no | prefix of the uMVS_Bluefin-style outputs **[code]** |
<!-- END GENERATED config -->

The vehicle itself is two kinds of colon-separated lines, which the extractor does not see
**[code]**:

- `HULLFORM_PROFILE: mass=…, buoyancy_kg=…, xg=…, yg=…, zg=…, xb=…, yb=…, zb=…, ixx=…, iyy=…, izz=…,
  length=…, diameter=…, cb=…, cd=…, cd_res=…, cd_axial=…, profile = x:R| x:R| …` for the main hull:
  masses in kg, positions in m from the hull origin, the profile from nose to tail as axial
  position and radius **[code]**. Drag coefficients not given are assumed **[code]**.
- `ADD_ACTUATOR: name=…, index=…, type=…, …` once per actuator. `type` is `control_surface`,
  `fixed_thruster`, `actuated_hull`, `buoyancy_engine` or `weight_shifter`; `index` is the
  `actuator_id` the commands use. Further keys: `orientation` (deg; 0 rudder, 90 elevator),
  `mass`, `buoyancy_kg`, `xg`…`zb`, `surface_area`, `surface_cl` (or `surface_ar` and
  `surface_deltae` to compute it), `taper_ratio`, `cord_length`, `xuudelta`…`nuudelta` and
  `xprop`…`npropsq` to give coefficients directly, `max_angle_rate`, `max_rpm_rate` and
  `is_deployed` **[code]**.

Example (the micro hybrid vehicle the `lamss_autonomy_moos_smoke` test uses, after the
missions-lamss `uSimUnderseaVehicle_Vlamss_microHybrid.plug`; trimmed):

```
ProcessConfig = uSimUnderseaVehicle_Vlamss
{
  AppTick = 4
  CommsTick = 4
  log_path = .
  log_name__time_sufix = false
  HULLFORM_PROFILE: mass=8.65, buoyancy_kg=8.65, xg=0.046, xb=0.046, zb=-0.01, ixx=0.017, iyy=0.402, izz=0.402, length=0.912, diameter=0.124, cd=1.1, cd_res=0.008, cd_axial=0.02, profile = 0.456:0.0| 0.253:0.062| -0.253:0.062| -0.456:0.0
  ADD_ACTUATOR: name=prop, index=21, type=fixed_thruster, Xprop=3.9763
  ADD_ACTUATOR: name=rudder_top, index=22, type=control_surface, orientation=0, xg=-0.42, xb=-0.42, zg=-0.0285, zb=-0.0285, surface_area=0.000977, surface_ar=3, surface_deltae=0.9
  ADD_ACTUATOR: name=fwd_trim_tank, index=28, type=buoyancy_engine, xg=0.4, xb=0.4, mass=1, buoyancy_kg=1
}
```

### Files, devices and external programs

- `<log_path>/<log_name>[<time stamp>].txt`: a summary of the computed hydrodynamic coefficients,
  written at start-up **[code]**. With `log_path` unset it is written at the root of the file
  system **[code]** **[test]**.

## Behaviour

At start-up it reads the vehicle, computes the hydrodynamic coefficients of the hull and of each
actuator (from the hull profile, or from the coefficients given), and writes their summary to the
log file **[code]**. Until the first `BATHY_Z`, the seabed is a built-in sloping placeholder about
1000 m deep **[code]**.

Each `Iterate()` (`AppTick`) **[code]**:

1. If more than 0.5 s passed since the last iteration, it skips the step (and returns `false`).
2. It integrates from the last iteration to now at `normal_thread_frequency`, or, for the first
   5 s × `MOOSTimeWarp`, at `startup_thread_frequency` with the pose held, so that the forces settle.
   Each step computes near-surface hydrostatics, grounding, hydrostatics, appendage forces, the
   main-hull dynamics (a 6×6 mass matrix inverted with newmat), moves each actuator toward its
   command at its maximum rate, and integrates velocity and pose.
3. It posts `NODE_REPORT`, `RAW_IMU_DATA`, `VECTORS_DEPTH_DATA`, `VECTORS_GROUNDTRUTH` and the
   `<prefix>*` state.
4. It converts the water current to the body frame.

On `ACTUATOR_DATA` it sets the commands of the actuators whose `index` matches and posts
`ACTUATOR_STATUS` **[code]** **[test]**. On `LAT_ORIGIN`/`LONG_ORIGIN` it re-expresses x/y in the
new origin **[code]**. `SIM_RESET_*` set the state directly **[code]**.

## Running it

- No lamss3 mission component launches it yet. In missions-lamss, the `auv` community's hybrid
  vehicles run it as `uSimUnderseaVehicle_Vlamss/microGlider` or `/XLHybrid` with a vehicle
  description per size (`uSimUnderseaVehicle_Vlamss_microHybrid.plug`, `_XLHybrid.plug`)
  **[code]**.
- Standalone: `uSimUnderseaVehicle_Vlamss <file>.moos --alias=uSimUnderseaVehicle_Vlamss` with a
  MOOSDB; the MOOS file needs `LatOrigin` and `LongOrigin` **[test]**. Without `--alias` (or a
  second argument) the MOOS name is `argv[0]` as typed **[code]**. `-e`, `-h`, `-i` and `-v` print
  an example, help, interface and version **[code]**; they are template left-overs.
- Tested by `lamss_autonomy_moos_smoke`: with pActuatorMap_HybridUUV and pControlEngine_Vlamss
  running and `umvs_bluefin_legacy_output_prefix = HYBRID_`, it checks `HYBRID_DEPTH`,
  `HYBRID_LATITUDE`, `RAW_IMU_DATA` and `ACTUATOR_STATUS` **[test]**.

## Known issues and open questions

- `LAT_ORIGIN` and `LONG_ORIGIN` each trigger the origin change on their own. The first one to
  arrive uses the other coordinate's previous new value, which is uninitialised before the first
  pair, so the vehicle's x/y can be re-expressed through a wrong intermediate origin **[code]**.
  Should the change wait for both?
- `SIM_RESET_HEADING` is used as radians while roll and pitch are converted from degrees; the
  source comment says degrees **[code]**.
- Every integration step's grounding check prints ten segment altitudes to stdout (about a
  thousand lines a second at 100 Hz) **[code]**.
- With `log_path` unset, the summary is written to `/` **[code]** **[test]**.
- `<prefix>YAW_RATE` is posted from the yaw acceleration `rdot`, not the rate `r` **[code]**.
- `VECTORS_DEPTH_DATA` has no reader; pControlEngine_Vlamss subscribes to `RAW_DEPTH_DATA`, which
  nothing posts **[code]**.
- `ACTUATOR_STATUS` always has `platform_id` 1, whatever `platform_id` is set **[code]**.
- An actuator without `type` has an uninitialised type **[code]**; `is_cray`, `vehicle_name` and
  `plot_name` have no effect (the OpenCV sketch is commented out) **[code]**.
- After a gap of more than 0.5 s between iterations (for example under load), the simulated time
  of that gap is dropped **[code]**.
- The AppCast report is empty; `-e` and `-i` are template left-overs **[code]**.

## History

- From GobySoft/lamss-shared `src/moos/SRToolbox/uSimUnderseaVehicle_Vlamss/` (imported at
  lamss-shared 043f556) **[code]**. Its banner dates it to 2022-03-01 (Supun Randeni) **[code]**;
  the clone the port was made from is shallow at 2022-11-02, so its history starts there. Later
  commits (Supun Randeni, 2022-11 to 2023-04) made the start-up delay proportional to time warp,
  took water current from `CURRENT_X`/`_Y`, made the integration rates configurable, added
  direct buoyancy commands, NaN filters, grounding, runtime re-initialisation (`SIM_RESET_*`) and
  `ACTUATOR_STATUS`.
- lamss3 port: builds with `lamss_add_app(... MOOS ...)` against `lamss_autonomy_protobuf`
  (`package lamss.autonomy.hybrid_uuv`), `lamss_core_supun_util` (`lamss::core::Body2NED`,
  `NED2Body`, `UpdateUTMDatum`) and the system newmat (`NEWMAT::Matrix`) in place of lamss's
  vendored copy; `-std=c++11` dropped; banners replaced by copyright and SPDX headers; formatted
  with clang-format; `-Wall -Wextra` fixes. Behaviour unchanged **[code]**.

