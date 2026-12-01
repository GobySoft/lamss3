---
title: uSimADCP_OceanModel
toolbox: virtual_ocean
kind: goby-moos-app
source: virtual_ocean/src/bin/uSimADCP_OceanModel/
inferred_by: Claude
inferred_from: 42b1259
status: inferred
reviewed_by:
reviewed_on:
launched_by: [virtual_ocean adcp_ocean_model component]
---

# uSimADCP_OceanModel

!!! warning "Inferred by Claude"
    Written by Claude from the source at `42b1259`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

uSimADCP_OceanModel simulates an ADCP from a HYCOM ocean model: at the vehicle's position
(`NAV_DATA`) and the current time it reads the east and north current at one or more depths above
the vehicle and publishes them, the first bin as two doubles and all bins as an `ADCPProfile`
**[code]**. It shares its NetCDF reader with `uSimCTD_OceanModel` and `uSVP_OceanModel`
**[code]**. It stands in for a real current profiler in simulation **[guess]**; in the mbat `hycom`
mission nothing but pLogger reads its output **[test]**.

## Interfaces

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `NAV_DATA` | MOOS | string: protobuf `goby.middleware.frontseat.protobuf.NodeStatus` (`parse_for_moos`) | `handle_nav_data` | vehicle position: `global_fix.lat`, `lon`, `depth` **[code]** | the latest message is kept; nothing is published until the first one **[code]** |
| `LAT_ORIGIN` | MOOS | double, deg | `handle_lat_origin` | new latitude origin of the local grid **[code]** | NaN ignored; reloads the model file (see Behaviour) **[code]** |
| `LONG_ORIGIN` | MOOS | double, deg | `handle_lon_origin` | new longitude origin of the local grid **[code]** | as `LAT_ORIGIN` |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `ADCP_CURRENT_X` | MOOS | double, m/s | `uSimADCP_OceanModel.cpp` | eastward current (`water_u`) of the first bin **[code]** | earth frame, not vehicle frame **[code]**; every `publish_interval` **[code]**; -0.013 to 0.005 in the mbat run **[test]** |
| `ADCP_CURRENT_Y` | MOOS | double, m/s | `uSimADCP_OceanModel.cpp` | northward current (`water_v`) of the first bin **[code]** | -0.037 to -0.016 in the same run **[test]** |
| `ADCP_PROFILE` | MOOS | string: protobuf `lamss.virtual_ocean.ADCPProfile` (`serialize_for_moos`) | `uSimADCP_OceanModel.cpp` | one `sample` per bin: `depth`, `current_east`, `current_north` **[code]** | e.g. `sample { depth: 1.3 current_east: -0.0031 current_north: -0.0348 }` **[test]** |
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `common` | GobyMOOSAppConfig |  | no | Configuration common to all Goby MOOS applications; `lat_origin`/`lon_origin` set the local grid used for interpolation **[code]** |
| `nc_file_type` | NetCdfFileEnum | `GDEM` | no | model format; only `HYCOM` is implemented, and anything else (including the default) exits at start-up **[code]** |
| `gdem_uvel_file` | string | `gdem_uvel.dat` | no | not used **[code]** (its description says "temperature file") |
| `gdem_vvel_file` | string | `gdem_vvel.dat` | no | not used **[code]** (its description says "salinity file") |
| `hycom_uv_file` | string | `hycom_uv_file.dat` | no | HYCOM NetCDF file with `water_u` and `water_v`, or a directory of `.nc` files played in natural sort order **[code]** |
| `mseas_file_path` | string | `mseas_uv_file.dat` | no | not used **[code]** |
| `month` | int32 | `0` | no | not used **[code]** |
| `fixed_model_start_time` | bool | `true` | no | `true`: the model's first time step is the app's start time; `false`: the model's own dates are used, wrapped modulo the model duration **[code]** |
| `minimum_altitude` | double | `0` | no | m above the vehicle of the first bin **[code]** |
| `number_altitudes` | int32 | `1` | no | number of bins **[code]** |
| `altitude_increment` | double | `1` | no | m between bins, going up **[code]** |
| `publish_interval` | double |  | no | seconds between samples **[code]**; truncated to whole seconds, and unset means every `app_tick` **[code]** |
<!-- END GENERATED config -->

Example (`uSimADCP_OceanModel --example_config`, without its comments and the `common` block):

```
ProcessConfig = uSimADCP_OceanModel
{
  nc_file_type: GDEM  # (GDEM, HYCOM, MSEAS, SIO, MATEOF)
  gdem_uvel_file: "gdem_uvel.dat"
  gdem_vvel_file: "gdem_vvel.dat"
  hycom_uv_file: "hycom_uv_file.dat"
  mseas_file_path: "mseas_uv_file.dat"
  month: 0
  fixed_model_start_time: true
  minimum_altitude: 0
  number_altitudes: 1
  altitude_increment: 1
  publish_interval:
}
```

The `adcp_ocean_model` component writes (`uSimADCP_OceanModel.moos.j2`, component defaults):

```
ProcessConfig = uSimADCP_OceanModel
{
  common { app_tick: 4 comm_tick: 4 }
  nc_file_type: HYCOM
  fixed_model_start_time: true
  hycom_uv_file: "<cache>/atlantic/mass_bay/hycom/mbat-dec2018-3days-uv.nc"
  minimum_altitude: 0
  number_altitudes: 1
  altitude_increment: 1
  publish_interval: 2
}
```

### Files, devices and external programs

- Reads the model through `lamss::virtual_ocean::LamssNetCdf` (`virtual_ocean/src/lib/henrik_util`)
  with the NetCDF C library **[code]**. A missing or unreadable file, or a missing variable, ends
  the app at start-up **[code]**.
- HYCOM files need `lat`, `lon`, `depth`, `time` and short-integer `water_u` and `water_v` with
  `scale_factor`, `add_offset` and `missing_value` **[code]**. The mbat file has 24 three-hour steps,
  40 depth levels and a 26 × 14 grid **[test]**.
- Built only when netsim is installed (`NETSIM_FOUND`) **[code]**; it includes a netsim header but
  uses nothing from it **[code]**.

## Behaviour

- Start-up loads the coordinates and time base of the HYCOM file and closes it **[code]**.
- Each `loop()` (`app_tick`) runs a sample when `publish_interval` has passed **[code]**. Bin `i` is
  at depth `NAV_DATA depth - (minimum_altitude + i * altitude_increment)`, so bins go up from the
  vehicle **[code]**, as for an upward-looking ADCP **[guess]**. With the defaults there is one bin at
  the vehicle depth **[code]**.
- Currents are interpolated as in `uSimCTD_OceanModel`: three nearest grid points in the horizontal,
  two model times, model depth levels; bins above the surface take the surface level **[code]**.
  Off the grid the values are NaN **[code]**.
- Model time, and the reload on `LAT_ORIGIN`/`LONG_ORIGIN`, are as in `uSimCTD_OceanModel`
  **[code]**.
- Unlike `uSimCTD_OceanModel`, it also publishes above the surface **[code]**.

## Running it

- Launched by the `adcp_ocean_model` mission component (`virtual_ocean/missions/component/`)
  **[code]**, which the mbat `hycom` variant puts on Macrura's main subsystem; the component reads
  `environment.ocean_model.uv_file` from the lamss-virtual-ocean bucket
  (`atlantic/mass_bay/hycom/mbat-dec2018-3days-uv.nc`) through the `ocean_data` template filter
  **[code]**. The component parameters `altitudes`, `altitude_increment`, `minimum_altitude` and
  `publish_interval` map to the configuration **[code]**.
- `lm m test mbat hycom --test-file mit/src/test/mission_mbat/hycom.yml`, then
  `check_ocean_model.py` checks `ADCP_CURRENT_X`/`Y` in Macrura's pLogger log against ±2 m/s (test
  `lamss_mit_mission_mbat_hycom_values`, off in CI) **[test]**. `ADCP_PROFILE` is not checked.
- Standalone: `MOOSDB` and `uSimADCP_OceanModel <file>.moos` with `nc_file_type: HYCOM`, then post
  a `NAV_DATA` `NodeStatus` inside the model grid.

## Known issues and open questions

- `got_nav_` is not initialised in the constructor (undefined behaviour before the first
  `NAV_DATA`) **[code]**.
- `number_altitudes: 0` (or negative) makes the first-bin reads `u_vel[0]`/`v_vel[0]` out of bounds
  **[code]**.
- The default `nc_file_type` (`GDEM`) exits at start-up, so the app needs `nc_file_type: HYCOM`
  **[code]**. Should the default be `HYCOM`, and the unused GDEM/MSEAS fields go?
- The shared HYCOM reader's issues apply: `u` is interpolated in time from the wrong reference (one
  step ahead) and `v` is extrapolated in the last step before the model wraps **[code]**; read
  errors are only reported when all four reads fail; six file opens per depth level per sample
  with stdout output each time; origin messages reload the model and restart its clock (details
  on the `uSimCTD_OceanModel` page) **[code]**.
- Are the bins meant to go up (upward-looking ADCP) or down, and is "altitude" the right word?
- Should `ADCP_CURRENT_X`/`Y` be in the vehicle frame, as a real ADCP reports, or stay in the
  earth frame?
- `publish_interval` is truncated to an `int` **[code]**.

## History

- From GobySoft/lamss-shared `src/moos/uSimADCP_OceanModel`, imported with its history; the
  `ADCPProfile` proto was imported with its history from GobySoft/lamss. The imported history of
  the three ocean-model apps has 8 commits from 2022-03-14 to 2023-02-28, all by Henrik Schmidt
  except one by Supun Randeni **[code]**.
- 2022-06-14 (Henrik Schmidt): navigation from `NAV_DATA` instead of `IFS_DATA_IN`, origin
  handling, multiple bins (`minimum_altitude`, `number_altitudes`, `altitude_increment`) and
  `ADCP_PROFILE`.
- lamss3 port: clang-format; protobuf package `lamss.virtual_ocean`; copyright headers rewritten;
  warnings fixed for `-Werror` (initialiser order, sign comparisons); built only where netsim is
  installed.
