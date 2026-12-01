---
title: GlideSlopeSpeed
toolbox: autonomy
kind: ivp-behavior
source: autonomy/src/lib/behaviors/glider/GlideSlopeSpeed/
inferred_by: Claude
inferred_from: 5d20c0b
status: inferred
reviewed_by:
reviewed_on:
launched_by: [none yet]
---

# GlideSlopeSpeed

!!! warning "Inferred by Claude"
    Written by Claude from the source at `5d20c0b`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

`BHV_GlideSlopeSpeed` is an IvP behavior for a glider (the LAMSS hybrid UUV in gliding mode) that
yo-yos between two depths by choosing among the glide slope and speed pairs the vehicle can
actually fly **[code]** **[guess]**. Each pair is a peak in the objective function over the
`glideslope` and `speed` domains; only the dives are offered while going down and only the climbs
while going up **[code]**. The helm's `DESIRED_GLIDESLOPE` becomes the pitch demand of
pControlEngine_Vlamss in gliding mode **[code]**.

## Interfaces

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `NAV_DEPTH` | MOOS (helm) | double | `BHV_GlideSlopeSpeed.cpp` | vehicle depth, m **[code]** | required: without it the behavior posts an error and no objective function **[code]** |
| `NAV_ALTITUDE` | MOOS (helm) | double | `BHV_GlideSlopeSpeed.cpp` | altitude, m **[code]** | read only when `min_altitude` is set; ≤ 0.1 means no bottom lock and is ignored **[code]** |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
<!-- END GENERATED publishes -->

Nothing is posted to the MOOSDB; the objective function goes to the helm over `glideslope` and
`speed`, and the helm posts `DESIRED_GLIDESLOPE`, which pControlEngine_Vlamss reads **[code]**.

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `glideslopes` | comma-separated doubles, deg | `-15, 15` | yes in practice | the glide slopes the vehicle can fly; negative dives, positive climbs **[code]** **[guess]** |
| `glidespeeds` | comma-separated doubles, m/s | `1.3, 1.3` | yes in practice | the speed at each glide slope, same order **[code]** |
| `utilities` | comma-separated doubles | `100, 100` | yes in practice | the peak utility of each (slope, speed) pair, same order **[code]** |
| `sigma_slope` | double, deg | none | yes | width of each peak along glide slope **[code]** |
| `sigma_speed` | double, m/s | none | yes | width of each peak along speed **[code]** |
| `allowed_direction` |  |  |  | internal to the AOF: the behavior sets it from the current direction; not a `.bhv` parameter **[code]** |
| `upper` | double, m | none | yes (or `min_depth`) | shallow turning depth **[code]** |
| `min_depth` | double, m | none | yes (or `upper`) | same as `upper` **[code]** |
| `lower` | double, m | none | yes (or `max_depth`) | deep turning depth **[code]** |
| `max_depth` | double, m | none | yes (or `lower`) | same as `lower` **[code]** |
| `min_altitude` | double, m | `2`, used only when given | no | turn up when the altitude falls to this **[code]** |
<!-- END GENERATED config -->

The standard IvPBehavior parameters (`name`, `pwt`, `condition`, `updates`, `duration`, ...) also
apply **[code]**. The helm must have `glideslope` and `speed` domains **[code]**; the hybrid
missions use `glideslope:-20:20:401` **[code]**.

Example (from `autonomy/src/test/moos_smoke/smoke.bhv`, with the values of the hybrid missions'
`bhv_deploy_racetrack.plug`):

```
Behavior = BHV_GlideSlopeSpeed
{
  name = glide_slope_speed
  min_depth = 10
  max_depth = 20
  min_altitude = 5
  glideslopes = -11, -9.3, 13.5, 20
  glidespeeds = 0.7, 0.6, 0.8, 0.9
  utilities = 95, 100, 100, 90
  sigma_slope = 0.2
  sigma_speed = 0.1
  condition = MODE == SMOKE
}
```

### Files, devices and external programs

None **[code]**.

## Behaviour

On each run (`onRunState`) **[code]**:

1. It needs `glideslope` in the helm's domain, both turning depths, and `NAV_DEPTH` (and
   `NAV_ALTITUDE` when `min_altitude` is set); otherwise it posts an error and returns no
   function.
2. Direction: at or above `upper` it goes down; at or below `lower` it goes up; with a valid
   altitude at or below `min_altitude` it goes up; otherwise it keeps the previous direction.
3. The objective function (`AOF_GlideSlopeSpeed`) at (slope, speed) is the sum over the configured
   pairs *i* whose slope has the sign of the direction (negative going down) of
   `utility_i · exp(-(|speed - speed_i| / sigma_speed + |slope - slope_i| / sigma_slope))`.
4. It is built with an `OF_Reflector` (the `build_info` parameter, or uniform pieces of 3×3
   points), normalised, and weighted by `pwt`.

```mermaid
stateDiagram-v2
  [*] --> Undecided
  Undecided --> Down: depth ≤ upper
  Undecided --> Up: depth ≥ lower or altitude ≤ min_altitude
  Down --> Up: depth ≥ lower or altitude ≤ min_altitude
  Up --> Down: depth ≤ upper
```

"Undecided" is the start: see the first open question **[code]**.

## Running it

- No lamss3 mission component uses it yet. In missions-lamss, the `auv` community's hybrid
  variant uses it in `bhv_deploy_racetrack.plug`, `bhv_deploy_loiter.plug` and
  `bhv_deploy_zigzag.plug`, with `activeflag`/`inactiveflag` setting `GLIDER_MODE` **[code]**.
- Built into `lamss_autonomy_behaviors`; load it as `BHV_GlideSlopeSpeed` with `ivp_behavior_dir`
  pointing at `<prefix>/lib/lamss/ivp_behaviors` (see the library's README) **[code]**.
- Tested by `lamss_autonomy_behaviors_load`: pHelmIvP loads it from `smoke.bhv`, builds it and
  starts driving **[test]**.

## Known issues and open questions

- The constructor sets the direction with `current_direc = -1`, which assigns the character 0xFF
  to a `std::string`, not `"-1"` **[code]**. Until the vehicle first reaches a turning depth the
  AOF's direction parses as 0, every pair is excluded, and the function is flat **[code]**. Was the
  intent to start going down (`"-1"`)?
- `sigma_slope` and `sigma_speed` have no defaults in the behavior: if either is missing the AOF
  divides by zero and the function is 0 (NaN at an exact match) **[code]**.
- `glidespeeds` and `utilities` must have at least as many entries as `glideslopes`; shorter lists
  are read past their end **[code]**.
- The "No 'depth' variable" error is posted when `glideslope` is missing from the domain
  **[code]**.
- `glideslope_set` is declared and never used **[code]**.

## History

- From GobySoft/lamss-shared `src/lib/lib_behaviors-henrik/` (imported at lamss-shared 043f556)
  **[code]**. First commit 2022-08-08 (Henrik Schmidt), "added Glide slope/speed coupled behavior
  prototype"; then a typo fix, `NAV_DEPTH` in place of `VEHICLE_DEPTH` (Supun Randeni, 2022-11-02),
  ignoring altitude 0 (2022-11-08) and a linear exponent in the AOF (2023-03-02).
- lamss3 port: built into `lamss_autonomy_behaviors` (`glider/GlideSlopeSpeed`) and created by
  `create_behavior.cpp`; classes in `lamss::autonomy`; `str2dbl_vec` from
  `lamss_core_henrik_util`; the AOF files keep the LGPL-3.0-or-later their banner stated; unused
  locals removed and `alt_set` initialised to `false` (it was read uninitialised when
  `min_altitude` was not given) **[code]**.

