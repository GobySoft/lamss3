---
title: pActuatorMap_HybridUUV
toolbox: autonomy
kind: app
source: autonomy/src/bin/pActuatorMap_HybridUUV/
inferred_by: Claude
inferred_from: 5d20c0b
status: inferred
reviewed_by:
reviewed_on:
launched_by: [none yet]
---

# pActuatorMap_HybridUUV

!!! warning "Inferred by Claude"
    Written by Claude from the source at `5d20c0b`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

pActuatorMap_HybridUUV is the actuator mixer of the LAMSS hybrid UUV **[guess]**: it turns the
roll, heading, pitch and speed correctives of pControlEngine_Vlamss into commands for the
vehicle's actuators (rudders, elevators, canards, one or two thrusters, moving weights, two or four
trim tanks and a main ballast tank), differently for the propelled and the gliding mode, and posts
them in `ACTUATOR_DATA` **[code]**. In simulation uSimUnderseaVehicle_Vlamss moves the vehicle from
`ACTUATOR_DATA` **[code]**. It also announces the mode to pControlEngine_Vlamss in `VEHICLE_MODE`
**[code]**. Which actuators exist and how they share each corrective is configuration **[code]**.

## Interfaces

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `CONTROL_COMMAND` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` (goby `serialize_for_moos`) | `ActuatorMap_Glider.cpp` | the correctives and desired course from pControlEngine_Vlamss **[code]** | NaN values are ignored; `desired_pitch` is kept as the glide angle; `desired_speed` 0 turns differential thrust off when so configured **[code]** |
| `CORRECTED_IMU_DATA` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` (goby `serialize_for_moos`) | `ActuatorMap_Glider.cpp` | corrected attitude from pControlEngine_Vlamss **[code]** | the roll is used by `enable_roll_compensated_fins` **[code]** |
| `GLIDER_MODE` | MOOS | string | `ActuatorMap_Glider.cpp` | `active` (any case) selects the gliding mode, anything else the propelled mode **[code]** | posted by the helm behaviors' `activeflag`/`inactiveflag` in the hybrid missions **[code]** |
| `DESIRED_BUOYANCY` | MOOS | double | `ActuatorMap_Glider.cpp` | desired buoyancy, scaled between `desired_buoyancy_min`, `_neutral` and `_max` **[code]** | used only with `enable_buoyancy_control` **[code]**; from BHV_ConstantBuoyancy's `buoyancy` domain **[guess]** |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `ACTUATOR_DATA` | MOOS | string: `lamss.autonomy.hybrid_uuv.Sim` with `act_data.actuator2` entries | `ActuatorMap_Glider.cpp` | one entry per enabled actuator: name, id and angle, rpm (thrust %), position, mass or buoyancy with its rate **[code]** **[test]** | every iteration, `platform_id` 1 **[code]**; read by uSimUnderseaVehicle_Vlamss and iHydroMAN_LAMSS **[code]** |
| `VEHICLE_MODE` | MOOS | string: `lamss.autonomy.hybrid_uuv.Frontseat` (goby `serialize_for_moos`) | `ActuatorMap_Glider.cpp` | `gliding` (glider mode id, pitch commands) or `propelled` (propelled mode id, no pitch commands) **[code]** **[test]** | on each `GLIDER_MODE` **[code]**; read by pControlEngine_Vlamss **[code]** |
| `ACTUATOR_MAP_CMD_ROLL` | MOOS | double | `ActuatorMap_Glider.cpp` | roll corrective as received **[code]** | propelled mode only, like the three below **[code]** |
| `ACTUATOR_MAP_CMD_RUDDER` | MOOS | double | `ActuatorMap_Glider.cpp` | rudder angle before roll mixing and zero offsets, deg **[code]** |  |
| `ACTUATOR_MAP_CMD_ELEVATOR` | MOOS | double | `ActuatorMap_Glider.cpp` | elevator angle before roll mixing and zero offsets, deg **[code]** |  |
| `ACTUATOR_MAP_CMD_CANARD` | MOOS | double | `ActuatorMap_Glider.cpp` | canard angle before zero offsets, deg **[code]** |  |
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `glide_mode_enable_rudder` | bool | `true` | no | gliding: rudders steer **[code]** |
| `glide_mode_enable_weight_roll` | bool | `false` | no | gliding: lateral moving weight rolls to turn **[code]** |
| `glide_mode_enable_weight_shift` | bool | `false` | no | gliding: axial moving weight pitches **[code]** |
| `glide_mode_enable_trim_tanks` | bool | `true` | no | gliding: trim tanks pitch and change weight; otherwise the main ballast tank changes weight **[code]** |
| `glide_mode_enable_elevator` | bool | `false` | no | gliding: publish the elevators (they stay at 0 in this mode) **[code]** |
| `glide_mode_enable_canard` | bool | `false` | no | gliding: canards pitch **[code]** |
| `glide_mode_trim_tank_arrangement` | `fwd_aft` or `fwd_aft_port_stbd` | none (uninitialised) | no | two or four trim tanks; any other value is reported and gives no tank commands **[code]** |
| `glide_mode_enable_list_with_trim_tanks` | bool | `false` | no | gliding, four tanks: port/starboard difference rolls to turn **[code]** |
| `glide_mode_trim_tank_type` | `variable_weight` or `variable_buoyancy` | none (uninitialised) | no | whether a tank command is a mass or a buoyancy **[code]** |
| `prop_mode_enable_elevator` | bool | `true` | no | propelled: elevators pitch **[code]** |
| `prop_mode_enable_canard` | bool | `false` | no | propelled: canards pitch **[code]** |
| `prop_mode_enable_differential_thrust` | bool | `false` | no | propelled: port and starboard thrusters steer instead of one propeller **[code]** |
| `prop_mode_disable_differential_thrust_at_zero_desired_speed` | bool | `false` | no | turn differential thrust off while the desired speed is 0, and on otherwise **[code]** |
| `prop_mode_enable_rudder` | bool | `true` | no | propelled: rudders steer **[code]** |
| `enable_buoyancy_control` | bool | `false` | no | the main ballast tank follows `DESIRED_BUOYANCY` **[code]** |
| `desired_buoyancy_max` | double | `10` | no | `DESIRED_BUOYANCY` that maps to the tank's most buoyant end **[code]** |
| `desired_buoyancy_min` | double | `-10` | no | `DESIRED_BUOYANCY` that maps to its least buoyant end **[code]** |
| `desired_buoyancy_neutral` | double | `0` | no | `DESIRED_BUOYANCY` that maps to its neutral value **[code]** |
| `main_ballast_tank_max` | double, kg | `0.8` | no | main ballast tank: largest command **[code]** |
| `main_ballast_tank_min` | double, kg | `0` | no | main ballast tank: smallest command **[code]** |
| `main_ballast_tank_neutral` | double, kg | `0.4` | no | main ballast tank: neutral command **[code]** |
| `main_ballast_tank_type` | `variable_weight` or `variable_buoyancy` | none (uninitialised) | no | whether a main ballast tank command is a mass or a buoyancy **[code]** |
| `rudder_limit` | double, deg | `20` | no | rudder angle limit **[code]** |
| `elevator_limit` | double, deg | `20` | no | elevator angle limit **[code]** |
| `canard_limit` | double, deg | `20` | no | canard angle limit **[code]** |
| `thrust_percentage_max` | double, % | `100` | no | thrust limit **[code]** |
| `thrust_percentage_min` | double, % | `0` | no | thrust floor **[code]** |
| `differential_thrust_percentage_limit` | double, % | `50` | no | largest port/starboard thrust difference for steering **[code]** |
| `zero_offset_upper_rudder` | double, deg | `0` | no | upper rudder: angle added to every command **[code]** |
| `zero_offset_lower_rudder` | double, deg | `0` | no | lower rudder: angle added to every command **[code]** |
| `zero_offset_port_elevator` | double, deg | `0` | no | port elevator: angle added to every command **[code]** |
| `zero_offset_stbd_elevator` | double, deg | `0` | no | starboard elevator: angle added to every command **[code]** |
| `zero_offset_port_canard` | double, deg | `0` | no | port canard: angle added to every command **[code]** |
| `zero_offset_stbd_canard` | double, deg | `0` | no | starboard canard: angle added to every command **[code]** |
| `enable_roll_compensated_fins` | bool | `false` | no | propelled: rotate the rudder/elevator demand by the vehicle's roll **[code]** |
| `weight_shift_limit_lateral` | double | `0.2` | no | lateral moving weight limit **[code]** |
| `weight_shift_limit_axial` | double | `0.3` | no | axial moving weight limit **[code]** |
| `fwd_trim_tank_max` | double, kg | `0.8` | no | forward trim tank: largest command **[code]** |
| `fwd_trim_tank_min` | double, kg | `0` | no | forward trim tank: smallest command **[code]** |
| `fwd_trim_tank_neutral` | double, kg | `0.4` | no | forward trim tank: neutral command **[code]** |
| `aft_trim_tank_max` | double, kg | `0.8` | no | aft trim tank: largest command **[code]** |
| `aft_trim_tank_min` | double, kg | `0` | no | aft trim tank: smallest command **[code]** |
| `aft_trim_tank_neutral` | double, kg | `0.4` | no | aft trim tank: neutral command **[code]** |
| `fwd_port_trim_tank_max` | double, kg | `0.8` | no | forward port trim tank: largest command **[code]** |
| `fwd_port_trim_tank_min` | double, kg | `0` | no | forward port trim tank: smallest command **[code]** |
| `fwd_port_trim_tank_neutral` | double, kg | `0.4` | no | forward port trim tank: neutral command **[code]** |
| `fwd_stbd_trim_tank_max` | double, kg | `0.8` | no | forward starboard trim tank: largest command **[code]** |
| `fwd_stbd_trim_tank_min` | double, kg | `0` | no | forward starboard trim tank: smallest command **[code]** |
| `fwd_stbd_trim_tank_neutral` | double, kg | `0.4` | no | forward starboard trim tank: neutral command **[code]** |
| `aft_port_trim_tank_max` | double, kg | `0.8` | no | aft port trim tank: largest command **[code]** |
| `aft_port_trim_tank_min` | double, kg | `0` | no | aft port trim tank: smallest command **[code]** |
| `aft_port_trim_tank_neutral` | double, kg | `0.4` | no | aft port trim tank: neutral command **[code]** |
| `aft_stbd_trim_tank_max` | double, kg | `0.8` | no | aft starboard trim tank: largest command **[code]** |
| `aft_stbd_trim_tank_min` | double, kg | `0` | no | aft starboard trim tank: smallest command **[code]** |
| `aft_stbd_trim_tank_neutral` | double, kg | `0.4` | no | aft starboard trim tank: neutral command **[code]** |
| `trim_limit` | double, kg | `0.1` | no | largest forward/aft tank difference for pitch **[code]** |
| `list_limit` | double, kg | `0.1` | no | largest port/starboard tank difference for roll **[code]** |
| `glider_mode_id` | unsigned | `2` | no | mode id announced for gliding **[code]** |
| `propelled_mode_id` | unsigned | `1` | no | mode id announced for propelled running **[code]** |
| `actuator_id_main_propeller` | unsigned | `21` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_top_rudder` | unsigned | `22` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_bottom_rudder` | unsigned | `23` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_port_elevator` | unsigned | `24` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_stbd_elevator` | unsigned | `25` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_axial_moving_weight` | unsigned | `26` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_lateral_moving_weight` | unsigned | `27` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_fwd_trimtank` | unsigned | `28` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_aft_trimtank` | unsigned | `29` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_main_ballast_tank` | unsigned | `30` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_port_thruster` | unsigned | `31` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_stbd_thruster` | unsigned | `32` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_fwd_port_trimtank` | unsigned | `33` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_fwd_stbd_trimtank` | unsigned | `34` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_aft_port_trimtank` | unsigned | `35` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_aft_stbd_trimtank` | unsigned | `36` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_port_canard` | unsigned | `38` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `actuator_id_stbd_canard` | unsigned | `37` | no | `actuator_id` of that actuator in `ACTUATOR_DATA` **[code]** |
| `pump_rate_fwd_trim_tank` | double | `500` | no | `mass_rate`/`buoyancy_rate` sent with that tank's command (the source says kg/s) **[code]** |
| `pump_rate_aft_trim_tank` | double | `500` | no | `mass_rate`/`buoyancy_rate` sent with that tank's command (the source says kg/s) **[code]** |
| `pump_rate_fwd_port_trim_tank` | double | `500` | no | `mass_rate`/`buoyancy_rate` sent with that tank's command (the source says kg/s) **[code]** |
| `pump_rate_fwd_stbd_trim_tank` | double | `500` | no | `mass_rate`/`buoyancy_rate` sent with that tank's command (the source says kg/s) **[code]** |
| `pump_rate_aft_port_trim_tank` | double | `500` | no | `mass_rate`/`buoyancy_rate` sent with that tank's command (the source says kg/s) **[code]** |
| `pump_rate_aft_stbd_trim_tank` | double | `500` | no | `mass_rate`/`buoyancy_rate` sent with that tank's command (the source says kg/s) **[code]** |
| `pump_rate_main_ballast_tank` | double | `500` | no | `mass_rate`/`buoyancy_rate` sent with that tank's command (the source says kg/s) **[code]** |
<!-- END GENERATED config -->

Example (the configuration the `lamss_autonomy_moos_smoke` test uses; set the three enumerations,
which have no defaults):

```
ProcessConfig = pActuatorMap_HybridUUV
{
  AppTick   = 4
  CommsTick = 4
  glide_mode_trim_tank_arrangement = fwd_aft
  glide_mode_trim_tank_type = variable_weight
  main_ballast_tank_type = variable_buoyancy
}
```

### Files, devices and external programs

None **[code]**.

## Behaviour

Each iteration (`AppTick`) it zeroes every command (tanks to their neutral values), maps the
latest correctives for the current mode, optionally maps `DESIRED_BUOYANCY`, and posts
`ACTUATOR_DATA` **[code]**. The mode starts as propelled (id 1) and changes on `GLIDER_MODE`
**[code]**.

```mermaid
stateDiagram-v2
  [*] --> Propelled
  Propelled --> Gliding: GLIDER_MODE=active / VEHICLE_MODE gliding
  Gliding --> Propelled: GLIDER_MODE=other / VEHICLE_MODE propelled
```

**Propelled mode** **[code]**:

- Speed: the speed corrective is the main thrust, or the common part of port and starboard thrust.
- Heading: rudders, differential thrust (clipped to `differential_thrust_percentage_limit`), or
  both, shared in proportion to their limits.
- Pitch: elevators, canards, or both, shared in proportion to their limits.
- Roll: added to the upper rudder and starboard elevator and subtracted from the lower rudder and
  port elevator. With `enable_roll_compensated_fins`, the rudder and elevator demands are first
  rotated by the vehicle's roll.
- Zero offsets are added, angles and thrusts clipped, and `ACTUATOR_MAP_CMD_*` posted. Elevator
  angles are negated in `ACTUATOR_DATA` **[code]** **[test]**.

**Gliding mode** **[code]**:

- Heading: rudders, lateral moving weight, or the port/starboard trim-tank difference (four tanks),
  alone or rudder plus one of the others, shared in proportion to their ranges.
- Speed: the speed corrective adds weight to the tanks when gliding down and removes it when
  gliding up (sign of the desired pitch from `CONTROL_COMMAND`).
- Pitch: axial moving weight, the forward/aft trim-tank difference (clipped to `trim_limit`),
  canards, or weight plus tanks, or tanks plus canards, shared in proportion to their ranges.
- With variable-buoyancy tanks every tank difference is negated. Without trim tanks the main
  ballast tank takes the weight change.
- Commands are clipped to each actuator's range.

**Buoyancy control** (`enable_buoyancy_control`) maps `DESIRED_BUOYANCY` linearly, separately
above and below neutral, onto the main ballast tank's range, in either mode **[code]**.

## Running it

- No lamss3 mission component launches it yet. In missions-lamss, the `auv` community runs it as
  `pActuatorMap_HybridUUV/XL` or `/micro` with a configuration per vehicle size
  (`pActuatorMap_HybridUUV_XL.plug`, `_micro.plug`) **[code]**.
- Standalone: `pActuatorMap_HybridUUV <file>.moos --alias=pActuatorMap_HybridUUV` with a MOOSDB
  **[test]**. Without `--alias` (or a second argument) the MOOS name is `argv[0]` as typed
  **[code]**. `-e`, `-h`, `-i` and `-v` print an example, help, interface and version **[code]**.
- Tested by `lamss_autonomy_moos_smoke`: it checks that `ACTUATOR_DATA` carries the propeller in
  propelled mode and, after `GLIDER_MODE=active`, a `gliding` `VEHICLE_MODE` and trim-tank commands
  **[test]**.

## Known issues and open questions

- `glide_mode_trim_tank_arrangement`, `glide_mode_trim_tank_type` and `main_ballast_tank_type` have
  no defaults: unset, the members are uninitialised and the tank commands depend on whatever value
  they hold **[code]**. Should they default to `fwd_aft`, `variable_weight` and
  `variable_buoyancy`?
- With trim tanks disabled and `enable_buoyancy_control` set, `ACTUATOR_DATA` holds two
  `main_ballast_tank` entries, one as mass and one as configured **[code]**.
- `glide_mode_enable_elevator` publishes the elevators in gliding mode, but nothing in gliding mode
  sets them, so they are always 0 there **[code]**.
- The `DESIRED_BUOYANCY` comment says a percentage with 50% neutral, but the mapping uses
  `desired_buoyancy_*` (default −10..10, neutral 0) **[code]**. Which is intended?
- The default actuator ids give the starboard canard 37 and the port canard 38, while the other
  pairs number port first **[code]**.
- The AppCast report, the `-e` example (`ProcessConfig = pActuatorMap_Glider`) and the `-i`
  interface are template left-overs **[code]**.

## History

- From GobySoft/lamss-shared `src/moos/SRToolbox/pActuatorMap_HybridUUV/` (imported at
  lamss-shared 043f556) **[code]**. Its banner dates it to 2022-10-01 (Supun Randeni) **[code]**; the
  clone the port was made from is shallow at 2022-11-02, so its history starts there. Nine later
  commits by Supun Randeni (2022-11 to 2023-04) added differential thrust, configurable actuator
  ids, canards and four trim tanks, variable-buoyancy tanks, main ballast tank control from
  `DESIRED_BUOYANCY` and configurable pump rates.
- lamss3 port: builds with `lamss_add_app(... MOOS ...)` against `lamss_autonomy_protobuf`
  (`package lamss.autonomy.hybrid_uuv`); an Emacs autosave file in the old history was dropped;
  banners replaced by copyright and SPDX headers; formatted with clang-format; `-Wall -Wextra`
  fixes (unnamed unused parameters; the glide-mode diagram became a block comment). Behaviour
  unchanged **[code]**.

