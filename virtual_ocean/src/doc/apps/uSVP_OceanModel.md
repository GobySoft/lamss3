---
title: uSVP_OceanModel
toolbox: virtual_ocean
kind: goby-moos-app
source: virtual_ocean/src/bin/uSVP_OceanModel/
inferred_by: Claude
inferred_from: 42b1259
status: inferred
reviewed_by:
reviewed_on:
launched_by: [virtual_ocean svp_ocean_model component]
---

# uSVP_OceanModel

!!! warning "Inferred by Claude"
    Written by Claude from the source at `42b1259`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

uSVP_OceanModel answers sound-speed-profile requests along a propagation path: given a source and
a receiver position (`SVP_REQUEST`), it asks for the bathymetry along the line between them
(`BATHY_REQUEST`, answered by `iNoaaBathy`), samples the water column at each range from an ocean
model, and publishes one profile per range with the bottom depth (`SVP_RESPONSE`) **[code]**. The
response is a list of netsim `WaterColumn`s, the range-dependent sound speed for BELLHOP ray tracing
(netsim's `iBellhop`) **[code]**. Requesters in lamss3 are `BHV_OptAcommsDepth`,
`uSimPassiveSonar` (`svp_updates`) and `uSimModemNetwork` (`mseas_svp_updates`) **[code]**; the
`svp_ocean_model` component turns on the last two in its subsystem. Models: GDEM (sound speed, or T and S), HYCOM and
MSEAS (T and S, Mackenzie sound speed), and an EOF representation with updatable weights and
simulated internal waves **[code]**.

## Interfaces

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `SVP_REQUEST` | MOOS | string: protobuf `netsim.SVP.protobuf.Request` (`parse_for_moos`) | `handle_svp_req` | `request_id`, `utc_time`, source and receiver lat/lon, `delta_range` and `delta_depth` (m) **[code]** | ignored while a request is in progress **[code]**; a request missing required fields is logged and still used **[code]** |
| `BATHY_RESPONSE` | MOOS | string: protobuf `netsim.SVP.protobuf.BathyResponse` (`parse_for_moos`) | `handle_bathy_response` | one elevation (m, negative down) per requested point **[code]** | used only when `request_id` matches the current request **[code]** |
| `LAMSS_ENVIRONMENT_UPDATE_IN` | MOOS | string: protobuf `lamss.core.LAMSS_ENVIRONMENT_UPDATE` (`parse_for_moos`) | `handle_eof_update` | new EOF weights (`eof_coef`: `num` from 1, `coef`) **[code]** | `EEOF` only; republishes `EOF_COEFFICIENTS` **[code]** |
| `EOF_INTERNAL_WAVE` | MOOS | string: protobuf `netsim.SVP.protobuf.EOFInternalWave` (`parse_for_moos`) | `handle_internal_wave` | internal wave: `period` (s), `wavelength` (m), `heading` (deg), and an amplitude factor per EOF **[code]** | `EEOF` only **[code]** |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `BELLHOP_REQUEST` | MOOS | string: protobuf `netsim.protobuf.iBellhopRequest` (`serialize_for_moos`) | `uSVP_OceanModel.cpp` | the response's water columns, `water_column_action: OVERWRITE` **[code]** | only with `testing_mode: true`, after each `SVP_RESPONSE` **[code]** |
| `BATHY_REQUEST` | MOOS | string: protobuf `netsim.SVP.protobuf.BathyRequest` (`serialize_for_moos`) | `uSVP_OceanModel.cpp` | lat/lon of each range point from the source towards the receiver **[code]** | one per `SVP_REQUEST` **[code]**; 5 points for a 1.4 km path with `delta_range: 500` **[test]** |
| `SVP_RESPONSE` | MOOS | string: protobuf `netsim.SVP.protobuf.Response` (`serialize_for_moos`) | `uSVP_OceanModel.cpp` | per range: `range` (m from the source), `bathymetry` (m, positive down) and `sample { depth cp }` from the surface to the bottom **[code]** | e.g. HYCOM, Massachusetts Bay: `range: 0 bathymetry: 40`, `cp` 1481.4 at 0 m to 1482.0 at 40 m **[test]** |
| `EOF_COEFFICIENTS` | MOOS | string: protobuf `netsim.SVP.protobuf.EOFCoefficients` (`serialize_for_moos`) | `uSVP_OceanModel.cpp` | current EOF weights, numbered from 1 **[code]** | `EEOF` only: at start-up and after each `LAMSS_ENVIRONMENT_UPDATE_IN` **[code]** |
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `common` | GobyMOOSAppConfig |  | no | Configuration common to all Goby MOOS applications; `lat_origin`/`lon_origin` set the local grid in which the path is laid out **[code]** |
| `initial_env` | Environment |  | yes | netsim `bellhop.protobuf.Environment`; only the first water column's samples are used, as the background profile below the model's valid depths (GDEM sound speed and EEOF) **[code]** |
| `nc_file_type` | NetCdfFileEnum | `GDEM` | no | model: `GDEM`, `HYCOM`, `MSEAS` or `EEOF` **[code]**; `SIO` exits at start-up **[code]** |
| `gdem_ssp_file` | string | `gdem_ssp_file.dat` | no | GDEM sound-speed NetCDF file (`GDEM`, `data_type: false`) **[code]** |
| `gdem_temp_file` | string | `gdem_temp_file.dat` | no | GDEM temperature file (`GDEM`, `data_type: true`) **[code]** |
| `gdem_sal_file` | string | `gdem_sal_file.dat` | no | GDEM salinity file (`GDEM`, `data_type: true`) **[code]** |
| `hycom_ts_file` | string | `hycom_ts_file.dat` | no | HYCOM NetCDF file with `water_temp` and `salinity`, or a directory of `.nc` files (`HYCOM`) **[code]** |
| `mseas_file_path` | string |  | no | MSEAS NetCDF file or directory (`MSEAS`) **[code]** |
| `octave_file_path` | string |  | no | not used **[code]** |
| `month` | int32 | `1` | no | GDEM month **[code]** |
| `data_type` | bool | `false` | no | GDEM only: `true` reads T and S and computes sound speed, `false` reads sound speed **[code]** |
| `fixed_model_start_time` | bool | `true` | no | `true`: the model's first time step is the app's start time; `false`: the model's own dates, wrapped modulo the model duration (HYCOM, MSEAS) **[code]** |
| `testing_mode` | bool | `false` | no | also publish each response as a `BELLHOP_REQUEST` **[code]** |
| `eof_file_path` | string | `ssp_file.nc` | no | EOF NetCDF file (`EEOF`) **[code]** |
| `depth_sampling_group` | repeated DepthSamplingGroup |  | no | `{max_depth, sampling}` (m): sample every `sampling` m down to `max_depth`, then the next group; replaces the request's `delta_depth` when given **[code]** |
| `eof_internal_wave` | EOFInternalWave |  | no | internal wave applied from start-up (`EEOF`), as `EOF_INTERNAL_WAVE` **[code]** |
<!-- END GENERATED config -->

Example (HYCOM, used for the run below; `uSVP_OceanModel --example_config` prints the full
`initial_env` and the other fields):

```
ProcessConfig = uSVP_OceanModel
{
  common { app_tick: 4 comm_tick: 4 }
  initial_env { water_column { sample { depth: 0 cp: 1480 } sample { depth: 100 cp: 1482 } } }
  nc_file_type: HYCOM
  hycom_ts_file: "<cache>/atlantic/mass_bay/hycom/mbat-box-dec2018-3days.nc"
}
```

### Files, devices and external programs

- Reads the model through `lamss::virtual_ocean::LamssNetCdf` (`virtual_ocean/src/lib/henrik_util`)
  with the NetCDF C library **[code]**; a missing file ends the app at start-up **[code]**.
- Writes `bathy_range.dat` in the working directory after each response: an `int` count, then
  `(range, depth)` pairs of `double`s, native byte order **[code]**, for a transmission-loss display
  (code comment) **[code]**.
- Depends on a bathymetry service answering `BATHY_REQUEST` (`iNoaaBathy` in netsim builds)
  **[code]**. Built only when netsim is installed (`NETSIM_FOUND`) **[code]**.

## Behaviour

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Requested: SVP_REQUEST (busy)
    Requested --> WaitingBathy: next loop, BATHY_REQUEST
    WaitingBathy --> Idle: BATHY_RESPONSE with the request_id, SVP_RESPONSE
```

- A request converts source and receiver to local x/y about `common.lat_origin`/`lon_origin` and
  sets `busy`; later requests are dropped until the response is published **[code]**.
- Range points: with `N = ceil(distance / delta_range) + 1`, points every `delta_range` from the
  source out to `N delta_range` (past the receiver), then further points every `5 delta_range` up
  to `floor(1.2 N) + 1` points in all **[code]**; a path shorter than `delta_range` gets the source
  point only **[code]**. All are sent in one `BATHY_REQUEST` **[code]**.
- On the matching `BATHY_RESPONSE`, each range is sampled from 0 m to its bottom depth, every
  `delta_depth` (or by `depth_sampling_group`), plus the bottom itself **[code]**.
- Sound speed: GDEM sound speed or EEOF profiles below the model's valid depths (NaN or negative)
  are replaced by `initial_env`, shifted to join the model profile **[code]**; T and S from GDEM,
  HYCOM or MSEAS below the valid depths are extrapolated linearly from the two shallower samples and
  turned into sound speed with Mackenzie **[code]**. Any remaining NaN or non-positive sound speed
  takes the previous sample's value **[code]**.
- HYCOM and MSEAS are sampled at the time the response is built, not the request's `utc_time`
  **[code]**. HYCOM sampling is that of `uSimCTD_OceanModel` (three grid points, two model times,
  depth levels) **[code]**.
- EEOF: each request first sets the weights of the EOFs named in the internal wave to
  `baseline * (1 + factor * sin(ωt - k·x))` at that range's position **[code]**.
- A request answered by a 5-point bathymetry produced a 5-range `SVP_RESPONSE` and
  `bathy_range.dat` 0.6 s after the bathymetry arrived **[test]**.

## Running it

- Launched by the `svp_ocean_model` mission component (`virtual_ocean/missions/component/`)
  **[code]**, which the `irminger_sea` environment puts beside an `iNoaaBathy` in Macrura's
  `sensor_sim` and Pelagia's `net_sim`, with its box's EOF set from the lamss-virtual-ocean bucket
  (`atlantic/irminger/eeof/`) **[code]**.
- In `lm m sim irminger bellhop` it answered uSimPassiveSonar's requests every 25 s, and in
  `irminger netsim` uSimModemNetwork's (8 of 8 in two minutes) **[test]**.
- In an earlier run (box 3) it published `EOF_COEFFICIENTS` at start-up; an `SVP_REQUEST`
  posted with `uPokeDB` from the datum to 1.4 km north-east was answered 1.5 s later through
  iNoaaBathy (4239 to 4250 m) with 5 ranges of 166 samples: 1509.4 m/s at the surface, 1487.7 m/s
  at 1000 m, 1527.2 m/s at 4000 m **[test]**. In `box1` the July 2015 set gave 1483.5 m/s at the
  surface and 1475.7 m/s at 200 m over 2992 m of water **[test]**.
- Standalone (as run for this page): `MOOSDB` and `uSVP_OceanModel <file>.moos` with the HYCOM block
  above, then post an `SVP_REQUEST` (`request_id`, `utc_time` non-zero, positions inside the model
  grid) and, after its `BATHY_REQUEST`, a `BATHY_RESPONSE` with the same `request_id` and one
  negative elevation per point **[test]**. Without `iNoaaBathy` or a posted response it waits
  forever.
- No automated test of its output; `lamss_mit_mission_irminger_generate` checks its configuration.

## Known issues and open questions

- uSimPassiveSonar's first requests had `receiver_lat: nan` and `receiver_lon: nan` (the array's
  position not yet known); iNoaaBathy answered with no depths and the `SVP_RESPONSE` had no water
  columns **[test]**.
- No timeout: if no matching `BATHY_RESPONSE` arrives, the app stays busy and drops every later
  `SVP_REQUEST` **[code]**.
- A request with `utc_time: 0` is meant to be skipped (code comment), but `busy` and
  `got_svp_request_` are set before the check, so it is processed with the previous request's
  source and receiver (uninitialised on the first) **[code]**.
- `initial_env` is read with the number of water columns as the sample count
  (`water_column(0).sample(i)` for `i < water_column_size()`), so with one water column only its
  first sample is used, and with more columns than samples it reads out of range **[code]**.
- `build_publish_svp_response` calls `fclose` on a null `FILE*` when `bathy_range.dat` cannot be
  opened **[code]**. Is `bathy_range.dat` still used by anything?
- `extract_c_gdem` reads `svp[i - 1]` at `i = 0` if the first sample is NaN after the background
  substitution, e.g. with an empty `initial_env` **[code]**.
- One HYCOM response opens and closes the netCDF file six times per model depth level per range
  and prints to stdout each time: 2400 opens and 1.9 MB of output for two 5-range requests
  **[test]**. The shared reader's time-interpolation issues (see `uSimCTD_OceanModel`) apply to its
  temperature and salinity **[code]**.
- The origin is fixed at start-up: `LAT_ORIGIN`/`LONG_ORIGIN` are not subscribed **[code]**.
- With `eof_internal_wave` configured, every `LAMSS_ENVIRONMENT_UPDATE_IN` re-applies it, replacing
  one set by `EOF_INTERNAL_WAVE` **[code]**. Intended?
- `testing_mode` builds a test `SVP_REQUEST` at start-up but does not publish it (commented out)
  **[code]**.
- Should HYCOM/MSEAS use the request's `utc_time`? `octave_file_path` and `SIO` look obsolete.

## History

- From GobySoft/lamss-shared `src/moos/uSVP_OceanModel`, imported with its history. The imported
  history of the three ocean-model apps has 8 commits from 2022-03-14 to 2023-02-28, all by Henrik
  Schmidt except one by Supun Randeni; this app is unchanged in it **[code]**. It is older: the
  header guard is dated 2015-01-02 and a code comment 2016-08-17 **[code]**.
- lamss3 port: clang-format; protobuf package `lamss.virtual_ocean`; copyright headers rewritten;
  warnings fixed for `-Werror` (initialiser order, sign comparisons); built only where netsim is
  installed.
