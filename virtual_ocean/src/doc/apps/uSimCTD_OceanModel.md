---
title: uSimCTD_OceanModel
toolbox: virtual_ocean
kind: goby-moos-app
source: virtual_ocean/src/bin/uSimCTD_OceanModel/
inferred_by: Claude
inferred_from: 42b1259
status: inferred
reviewed_by:
reviewed_on:
launched_by: [virtual_ocean ctd_ocean_model component]
---

# uSimCTD_OceanModel

!!! warning "Inferred by Claude"
    Written by Claude from the source at `42b1259`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

uSimCTD_OceanModel simulates a CTD from a gridded ocean model: at the vehicle's position and depth
(`NAV_DATA`) and the current time it reads temperature and salinity from NetCDF model files,
computes the sound speed (Mackenzie), and publishes all three **[code]**. HYCOM, GDEM and MSEAS
files are supported **[code]**; missions use HYCOM **[code]**. It stands in for a real CTD in
simulation, where the vehicle should see a time-varying, realistic water column rather than a
fixed table (compare `uSimCTD`) **[guess]**. On Macrura, `iFrontSeat` subscribes to its
`CTD_TEMPERATURE` and `CTD_SALINITY` **[test]**; nothing reads `CTD_SOUND_VELOCITY` in that
mission **[test]**.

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
| `CTD_SOUND_VELOCITY` | MOOS | double, m/s | `uSimCTD_OceanModel.cpp` | Mackenzie sound speed from the model T and S at the vehicle depth **[code]** | every `publish_interval` while depth ≥ 0 **[code]**; 1481.2 to 1481.6 in Massachusetts Bay, December 2018 HYCOM **[test]** |
| `CTD_TEMPERATURE` | MOOS | double, °C | `uSimCTD_OceanModel.cpp` | model temperature at the vehicle position and depth **[code]** | 8.42 to 8.47 in the same run **[test]**; NaN off the model grid **[code]** |
| `CTD_SALINITY` | MOOS | double, PSU | `uSimCTD_OceanModel.cpp` | model salinity at the vehicle position and depth **[code]** | 32.75 in the same run **[test]** |
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `common` | GobyMOOSAppConfig |  | no | Configuration common to all Goby MOOS applications; `lat_origin`/`lon_origin` set the local grid used for interpolation **[code]** |
| `nc_file_type` | NetCdfFileEnum | `GDEM` | no | model format: `GDEM`, `HYCOM` or `MSEAS` **[code]**; `SIO` and `MATEOF` are accepted by the proto but the app exits at start-up **[code]** |
| `gdem_temp_file` | string | `gdem_temp.dat` | no | GDEM temperature NetCDF file (`GDEM` only) **[code]** |
| `gdem_sal_file` | string | `gdem_sal.dat` | no | GDEM salinity NetCDF file (`GDEM` only) **[code]** |
| `hycom_ts_file` | string | `hycom_ts_file.dat` | no | HYCOM NetCDF file with `water_temp` and `salinity`, or a directory of `.nc` files played in natural sort order (`HYCOM` only) **[code]** |
| `mseas_file_path` | string |  | no | MSEAS NetCDF file or directory (`MSEAS` only) **[code]** |
| `octave_file_path` | string |  | no | not used **[code]** |
| `month` | int32 | `0` | no | GDEM month; per the proto, `<= 0` uses the current month **[code]** |
| `fixed_model_start_time` | bool | `true` | no | `true`: the model's first time step is the app's start time; `false`: the model's own dates are used, wrapped modulo the model duration **[code]** |
| `publish_interval` | double |  | no | seconds between samples **[code]**; truncated to whole seconds, and unset means every `app_tick` **[code]** |
<!-- END GENERATED config -->

Example (`uSimCTD_OceanModel --example_config`, without its comments and the `common` block):

```
ProcessConfig = uSimCTD_OceanModel
{
  nc_file_type: GDEM  # (GDEM, HYCOM, MSEAS, SIO, MATEOF)
  gdem_temp_file: "gdem_temp.dat"
  gdem_sal_file: "gdem_sal.dat"
  hycom_ts_file: "hycom_ts_file.dat"
  mseas_file_path: ""
  octave_file_path: ""
  month: 0
  fixed_model_start_time: true
  publish_interval:
}
```

The `ctd_ocean_model` component writes (`uSimCTD_OceanModel.moos.j2`):

```
ProcessConfig = uSimCTD_OceanModel
{
  common { app_tick: 4 comm_tick: 4 }
  nc_file_type: HYCOM
  fixed_model_start_time: true
  hycom_ts_file: "<cache>/atlantic/mass_bay/hycom/mbat-box-dec2018-3days.nc"
  publish_interval: 1
}
```

### Files, devices and external programs

- Reads the model through `lamss::virtual_ocean::LamssNetCdf` (`virtual_ocean/src/lib/henrik_util`)
  with the NetCDF C library **[code]**. A missing or unreadable file, or a missing variable, ends
  the app at start-up **[code]**.
- HYCOM files need `lat`, `lon`, `depth`, `time` and short-integer `water_temp` and `salinity`
  with `scale_factor`, `add_offset` and `missing_value` **[code]**. The mbat file has 24 three-hour
  steps (3 days), 40 depth levels from 0 to 5000 m and a 26 × 14 grid **[test]**.
- Built only when netsim is installed (`NETSIM_FOUND`), and links netsim's acoustics toolbox
  **[code]**.

## Behaviour

- Start-up loads the coordinates and time base of the configured model and closes the file
  **[code]**.
- Each `loop()` (`app_tick`) runs a sample when `publish_interval` has passed **[code]**. A sample
  takes the latest `NAV_DATA` and asks the model for T and S at its latitude, longitude and depth
  **[code]**.
- HYCOM sampling: the three grid points nearest the vehicle are interpolated linearly in the
  horizontal (`interp_triangle`), the two model times around the current time linearly in time,
  and the model depth levels linearly in depth **[code]**. If the nearest grid point is farther
  from the vehicle than the three points are from each other (off the grid), the result is NaN
  **[code]**. Depths outside the model levels take the
  nearest level **[code]**.
- Model time: with `fixed_model_start_time: true` the first model step is the app's start time,
  and the model repeats every model duration (72 h for the mbat file) **[code]**. With a directory
  of files, successive durations step through the files **[code]**.
- At depth < 0 (above the surface) nothing is published **[code]**.
- A `LAT_ORIGIN` or `LONG_ORIGIN` sets a flag; the next `loop()` re-initialises the geodesy and
  reloads the model file, which also restarts the model clock when `fixed_model_start_time` is
  true **[code]**. On Macrura `pLamssMissionManager` posts both, with unchanged values, at start-up
  **[test]**.

## Running it

- Launched by the `ctd_ocean_model` mission component (`virtual_ocean/missions/component/`)
  **[code]**, which the mbat `hycom` variant puts on Macrura's main subsystem; the component reads
  `environment.ocean_model.ts_file` from the lamss-virtual-ocean bucket
  (`atlantic/mass_bay/hycom/mbat-box-dec2018-3days.nc`) through the `ocean_data` template filter
  **[code]**.
- `lm m test mbat hycom --test-file mit/src/test/mission_mbat/hycom.yml`, then
  `check_ocean_model.py` checks that the values in Macrura's pLogger log lie within physical
  bounds for the bay (test `lamss_mit_mission_mbat_hycom_values`, off in CI) **[test]**.
- Standalone: `MOOSDB` and `uSimCTD_OceanModel <file>.moos` with the block above, then post a
  `NAV_DATA` `NodeStatus` inside the model grid.

## Known issues and open questions

- `got_nav_` is not initialised in the constructor, so a sample before the first `NAV_DATA` can
  run on a default position (undefined behaviour) **[code]**.
- In `LamssNetCdf::get_hycom_profile` the time interpolation of the first variable (temperature)
  is measured from `utc_vec_[indx_1]` and that of the second (salinity) from `utc_vec_[indx_2]`,
  while `utc_vec_` is offset by one step (`(i - 1) * delta`) **[code]**. By reading the code,
  temperature is extrapolated one step ahead and, in the last step before the model wraps,
  salinity is extrapolated by about the number of model steps **[guess]**. The mission test is too
  short to reach the wrap.
- The same function checks netCDF read errors with `(status_s_1 && status_s_2 && ...) != NC_NOERR`,
  which reports an error only when all four reads fail **[code]**.
- Below the bottom at a grid point the values are NaN; the fallback compares the requested depth
  with the last valid temperature or salinity value instead of a depth (`dep_[idx] >=
  nc_salt[salt_NaN_idx - 1]`), and reads index -1 when the first level is already NaN **[code]**.
- Each sample opens and closes the netCDF file six times per model depth level (three grid points,
  two times) and rereads its coordinates each time, printing several lines to stdout every time
  **[code]**: 240 opens per sample for the mbat file **[guess]**.
- Every origin message reloads the model and, with `fixed_model_start_time`, restarts the model
  clock, even when the origin has not changed **[code]**. `initialize_hycom_nc` also appends to its
  file list without clearing it, so a reload duplicates every file in the list **[code]**.
- `publish_interval` is truncated to an `int`, so fractional intervals are lost **[code]**.
- `octave_file_path` is unused, and `SIO`/`MATEOF` exit at start-up. Can they be removed?
- Should the sample use the `NAV_DATA` time rather than the time of the sample?

## History

- From GobySoft/lamss-shared `src/moos/uSimCTD_OceanModel`, imported with its history. The
  imported history of the three ocean-model apps has 8 commits from 2022-03-14 to 2023-02-28, all
  by Henrik Schmidt except one by Supun Randeni; the app is complete in the first of them, so it is
  older **[code]** (copyright from 2015 **[code]**).
- 2022-06-14 (Henrik Schmidt): navigation from `NAV_DATA` instead of `IFS_DATA_IN`, and
  `LAT_ORIGIN`/`LONG_ORIGIN` handling. 2022-11-08 (Henrik Schmidt): nothing published above the
  surface.
- lamss3 port: clang-format; protobuf package `lamss.virtual_ocean`; copyright headers rewritten;
  warnings fixed for `-Werror` (initialiser order, sign comparisons); built with
  `-Wno-array-bounds -Wno-stringop-overflow` for a GCC 13 false positive on the one-element depth
  vector; built only where netsim is installed.
