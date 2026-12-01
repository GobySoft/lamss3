---
title: iDurip
toolbox: sonar
kind: goby-moos-app
source: sonar/src/bin/iDurip/
inferred_by: Claude
inferred_from: 4dc2eb3
status: inferred
reviewed_by:
reviewed_on:
launched_by: [sonar durip component]
---

# iDurip

!!! warning "Inferred by Claude"
    Written by Claude from the source at `4dc2eb3`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

iDurip is the driver of MIT's DURIP towed array: it reads the array's 32 hydrophones and its
non-acoustic sensors (NAS: fore and aft compass, pitch and temperature, aft depth) through an RTD
DM7820 digital I/O board, using [lib_durip](../libraries/durip.md) **[code]**. It writes the
acoustic data to two-second files and announces each in `SONAR_FILENAME` **[code]**, which
[pLamssCBF](pLamssCBF.md) beamforms, as virtual_ocean's `uSimPassiveSonar` files are in
simulation **[guess]**. From the two compasses and the vehicle's navigation it also publishes the
array's heading, pitch and position **[code]**, the same quantities [pLamssAEL](pLamssAEL.md)
estimates from the vehicle's track **[guess]**. It needs the board: there is no simulation mode
**[code]**.

## Interfaces

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `NAV_HEADING` | MOOS | double | `iDurip.cpp` | vehicle heading, degrees **[code]** | averaged with the array's heading for the direction of the array offset; 0 until received **[code]** |
| `NAV_X` | MOOS | double | `iDurip.cpp` | vehicle x on the local grid, m **[code]** | 0 until received **[code]** |
| `NAV_Y` | MOOS | double | `iDurip.cpp` | vehicle y on the local grid, m **[code]** | 0 until received **[code]** |
| `NAV_Z` | MOOS | double | `iDurip.cpp` | vehicle z, m (negative down) **[guess]** | 0 until received **[code]** |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `cfg_.directory_moos_var()` (built at run time) | MOOS | string | `iDurip.cpp` | the directory of this run's files, `<file_write_directory>/DURIP_<UTC time>` **[code]** | `VSA_DIR` by default, `SONAR_DIR` from the component; string, once at start-up **[code]** |
| `cfg_.frame_moos_var()` (built at run time) | MOOS | double | `iDurip.cpp` | index of the file just written **[code]** | `VSA_FRAME` by default, `SONAR_FILE_NUM` from the component; once a file **[code]** |
| `cfg_.aco_file_name_moos_var()` (built at run time) | MOOS | string | `iDurip.cpp` | path of the acoustic file just written **[code]** | `SONAR_FILENAME`; once a file, after the frame number **[code]**; read by pLamssCBF **[code]** |
| `cfg_.heading_moos_var()` (built at run time) | MOOS | double | `iDurip.cpp` | array heading, degrees [0, 360) **[code]** | once a NAS sample; only when `heading_moos_var` is set in the configuration, not from its default **[code]** |
| `cfg_.pitch_moos_var()` (built at run time) | MOOS | double | `iDurip.cpp` | array pitch, radians [-π, π) **[code]** | once a NAS sample; only when `pitch_moos_var` is set in the configuration **[code]** |
| `cfg_.nas_moos_var()` (built at run time) | MOOS | string | `iDurip.cpp` | the NAS sample as decoded: `lamss.sonar.NASSample` **[code]** | `DURIP_NAS`; serialized with `serialize_for_moos`, once a NAS sample (10 Hz by default) **[code]** |
| `cfg_.x_moos_var()` (built at run time) | MOOS | double | `iDurip.cpp` | array centre x on the local grid, m **[code]** | once a NAS sample; only when both `x_moos_var` and `y_moos_var` are set in the configuration **[code]** |
| `cfg_.y_moos_var()` (built at run time) | MOOS | double | `iDurip.cpp` | array centre y on the local grid, m **[code]** | as `x_moos_var` **[code]** |
| `cfg_.ael_nav_var()` (built at run time) | MOOS | string | `iDurip.cpp` | array position and attitude: serialized `lamss.sonar.ArrayNavigation` **[code]** | `AEL_NAV` by default, `DURIP_AEL_NAV` from the component; `ael_utc` is the NAS sample's time, heading in degrees, pitch in radians, roll 0, `ael_z` = `NAV_Z` + `inline_array_offset`·sin(pitch) **[code]** |
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `common` | GobyMOOSAppConfig |  | no | Configuration common to all Goby MOOS applications |
| `durip_config` | DuripDriverConfig |  | yes | the driver's configuration, a `lamss.sonar.DuripDriverConfig`: file length (`file_size`, `file_size_units`, default 2 s), first index (`file_index`), file name formats (`ACO%09ld.DAT`, `NAS%09ld.DAT`), `file_write_directory` (default `.`), NAS rate (`non_acoustic_frequency`, 10 Hz), array `gain` (0, 6, 12 or 18 dB, each with a self-test variant) and `write_debug_file`; see [lib_durip](../libraries/durip.md) **[code]** |
| `frame_moos_var` | string | `VSA_FRAME` | no | variable for the file index **[code]** |
| `directory_moos_var` | string | `VSA_DIR` | no | variable for the run's data directory **[code]** |
| `aco_file_name_moos_var` | string | `SONAR_FILENAME` | no | variable for the acoustic file's path **[code]** |
| `heading_moos_var` | string | `AEL_HEADING` | no | variable for the array heading; published only when set **[code]** |
| `pitch_moos_var` | string | `AEL_PITCH` | no | variable for the array pitch; published only when set **[code]** |
| `nas_moos_var` | string | `DURIP_NAS` | no | variable for each decoded NAS sample **[code]** |
| `ael_nav_var` | string | `AEL_NAV` | no | variable for `ArrayNavigation` **[code]** |
| `calibration` | Calibration |  | no | degrees added to each compass reading before averaging: `hdg_fore_offset`, `hdg_aft_offset`, `pitch_fore_offset`, `pitch_aft_offset`, all 0 by default **[code]** |
| `x_moos_var` | string | `AEL_X` | no | variable for the array x; published only when both x and y are set **[code]** |
| `y_moos_var` | string | `AEL_Y` | no | variable for the array y **[code]** |
| `inline_array_offset` | double | `-38.5` | no | distance of the array centre from the vehicle along the mean heading, m; negative is astern **[code]** |
| `nas_averaging_window_length` | uint32 | `1` | no | NAS samples in each running median, at least 1 **[code]** |
<!-- END GENERATED config -->

Example (from `iDurip.moos`):

```
ProcessConfig = iDurip
{
  common { app_tick: 10 comm_tick: 10 }

  durip_config {
    file_size: 2
    file_size_units: SECONDS
    file_write_directory: "/tmp"
    gain: GAIN_0DB
  }
  frame_moos_var: "SONAR_FILE_NUM"
  directory_moos_var: "SONAR_DIR"
  heading_moos_var: "DURIP_AEL_HEADING"
  pitch_moos_var: "DURIP_AEL_PITCH"
  x_moos_var: "DURIP_AEL_X"
  y_moos_var: "DURIP_AEL_Y"
  ael_nav_var: "DURIP_AEL_NAV"
  inline_array_offset: -38.8
  nas_averaging_window_length: 1
}
```

### Files, devices and external programs

- Opens the DM7820 with minor number 0 through RTD's userspace library and kernel driver
  **[code]**; neither is in lamss3, see [lib_durip](../libraries/durip.md#installing-the-dm7820-library).
- Creates `<file_write_directory>/DURIP_<YYYYMMDDTHHMMSS>` (UTC) at start-up; the parent must
  exist **[code]**.
- For each file, at index *n*: `ACO<n>.DAT`, the 32 hydrophones as float32 µPa, hydrophone-major
  (all samples of hydrophone 0, then 1, ...), followed by 8 zero bytes; `NAS<n>.DAT`, a text file
  of the NAS samples; and with `write_debug_file`, `ACO<n>.DAT.debug`, the raw 16-bit words
  **[code]**. File formats are in [lib_durip](../libraries/durip.md#data-files).
- Old files are never deleted **[code]**: 2 s of 32 channels is 3 MB, about 5.5 GB an hour
  **[code]**.

## Behaviour

- Nothing happens until the first `loop()`: then the driver opens and configures the board,
  starts its DMA and its copying thread, and powers the array on; only after that is the
  configuration applied (file size, data directory, gain), and `directory_moos_var` published
  **[code]**. With a gain other than `GAIN_0DB` the array is power-cycled and sent one pulse per
  gain step **[code]**.
- It then catches SIGINT, SIGTERM and SIGQUIT, which turn the array off, reset and close the board
  and exit with status 1 **[code]**.
- Every `loop()` (`app_tick`, 10 Hz by default) runs the driver: when two seconds of data are
  buffered it finds the sample sync words, writes the files, and publishes the frame number and
  then the file name **[code]**. A FIFO overflow on the board resets the driver **[code]**.
  Exceptions from this are logged as warnings and the app carries on **[code]**.
- Exceptions while starting are not caught: without a board, iDurip prints
  `uncaught exception: Failed with DM7820 error number: -1` and exits with status 1 **[test]**.
- Each NAS sample (every 1200 samples, 10 Hz): the fore and aft heading and pitch, plus their
  `calibration` offsets, go into running medians of `nas_averaging_window_length` samples; the
  array heading and pitch are the means of the fore and aft medians, and the array centre is
  `inline_array_offset` from the vehicle along the mean of the array's and the vehicle's headings
  **[code]**. The unit test `lamss_sonar_durip_util_test` checks this geometry **[test]**.

## Running it

- The sonar toolbox's `durip` component runs it at run time only (`run_only`), and the mit
  Bluefin 21 platform lists that component in `run_components`, so `lm m run` on macrura or
  unicorn starts it and simulation does not **[code]**.
- It is built only when RTD's DM7820 library is found (`LAMSS_SONAR_DURIP`) **[code]**; on a
  machine without it, `lamss build` says so and skips it.
- `iDurip -e` prints the full configuration and needs no board **[test]**. Standalone, on the
  vehicle: `MOOSDB iDurip.moos` and `iDurip iDurip.moos` in `sonar/src/bin/iDurip/`.
- There is no smoke test: every path past start-up needs the board.

## Known issues and open questions

- The four `*_moos_var` outputs for heading, pitch, x and y are published only when the variable
  is set explicitly, while `ael_nav_var`, `nas_moos_var` and the file variables are published
  from their defaults too **[code]**. Is that intended, to keep iDurip from overriding
  pLamssAEL's `AEL_*`?
- With its defaults, iDurip and pLamssAEL both publish `AEL_NAV` **[code]**; the component moves
  iDurip's to `DURIP_AEL_*`. Which should feed the trackers on the vehicle: the compass-based
  position here, or pLamssAEL's track-based one?
- The NAS time (`ael_utc`) is the time of the buffer being read plus the sample's offset from the
  start of the file, so it runs ahead by 50 ms for each buffer already passed **[code]**.
- `NAV_X`, `NAV_Y`, `NAV_Z` and `NAV_HEADING` are 0 until received, and their age is not checked
  **[code]**.
- `inline_array_offset` defaults to -38.5 m while pLamssAEL and the passive sonar component use
  -38.8 m; the component sets -38.8 **[code]**. Which is the array's measured centre?
- The signal handler calls `std::cout`, the driver's destructor and `exit`, none of which is safe
  in a signal handler **[code]**.

## History

- From GobySoft/lamss-internal `src/moos/iDurip`; the file headers date it to 2011-11-20 (Toby
  Schneider). lamss-internal was imported from a shallow clone, so the history starts with
  2018-09-20 (Supun Randeni), which adds every file; after it, Toby Schneider's Goby3 update
  (2019-07-08), "Read configuration only after we start the array" (2019-12-12) and Ubuntu 22.04
  fixes (2024-04-11).
- lamss3 port: imported with lib_durip; clang-format; built with `lamss_add_app` against
  `lamss::sonar_durip` only when the DM7820 library is found; config proto in package
  `lamss.sonar`, proto2; the Goby 1 branch removed; `ArrayNavigation` is
  `lamss.sonar.ArrayNavigation`; the signal action is zero-initialised and the averaging window
  is at least one sample; example `.moos` and the `durip` mission component added.
