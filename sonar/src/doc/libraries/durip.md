---
title: durip
toolbox: sonar
kind: library
source: sonar/src/lib/durip/
inferred_by: Claude
inferred_from: 4dc2eb3
status: inferred
reviewed_by:
reviewed_on:
launched_by: []
---

# durip

!!! warning "Inferred by Claude"
    Written by Claude from the source at `4dc2eb3`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

lib_durip records MIT's DURIP towed array through an RTD DM7820 digital I/O board and decodes its
non-acoustic sensors (NAS) **[code]**. It is two libraries **[code]**:

- `lamss_sonar_durip` (`lamss::sonar_durip`, `sonar/src/lib/durip/`): the board driver,
  `DM7820DuripController`, built only when RTD's DM7820 library is found
  (`LAMSS_SONAR_DURIP`);
- `lamss_sonar_durip_util` (`lamss::sonar_durip_util`, `sonar/src/lib/durip_util/`): the
  angle helpers and the averaging of the two compasses, which need no board and are always built.

Its configuration and NAS messages, `lamss.sonar.DuripDriverConfig` and `lamss.sonar.NASSample`,
are in `lamss/sonar/durip.proto` in `lamss::sonar_protobuf` **[code]**. Its only user is
[iDurip](../apps/iDurip.md) **[code]**.

## Interfaces

A library has no MOOS interface **[code]**.

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
<!-- END GENERATED config -->

`DuripDriverConfig` **[code]**:

| Field | Default | Meaning |
|---|---|---|
| `file_size`, `file_size_units` | 2, `SECONDS` | length of each file in `SAMPLES`, `MICROSECONDS` or `SECONDS`; converted to samples at 12 kHz when applied |
| `file_index` | 0 | index of the first file |
| `file_name_format_acoustic`, `file_name_format_non_acoustic` | `ACO%09ld.DAT`, `NAS%09ld.DAT` | Boost.Format patterns given the file index |
| `file_write_directory` | `.` | parent of the run's `DURIP_<UTC time>` directory |
| `non_acoustic_frequency` | 10 | NAS samples kept per second (the array sends one with every 12 kHz sample) |
| `gain` | `GAIN_0DB` | 0, 6, 12 or 18 dB, or the same with the array's self-test (`*_SELF_TEST`) |
| `write_debug_file` | false | also write the raw words of each file to `ACO<n>.DAT.debug` |

### Files, devices and external programs

- RTD's DM7820 userspace library (`librtd-dm7820`, header `dm7820_library.h`) and its kernel
  driver, which are not part of lamss3 **[code]**. The board is opened with minor number 0
  **[code]**.
- The data files below, and `hexdump.sh`, which prints a debug file as one 43-word sample per
  line **[code]**.

#### Data files

Every sample from the array is 43 16-bit words: two sync words (`0xFE6B`, `0x2840`), 32
hydrophones, aft depth, fore heading, fore temperature, fore pitch, aft heading, aft temperature,
aft pitch, gain/calibration status and error status **[code]**.

- `ACO<n>.DAT`: float32 hydrophone values in µPa, the signed counts times 45770, 22880, 11440 or
  5721 for 0, 6, 12 or 18 dB, hydrophone-major (`[h * samples + s]`); the file is sized for an
  8-byte timestamp that is not written, so it ends with 8 zero bytes **[code]**.
- `NAS<n>.DAT`: text. A header of six lines (start time in UNIX seconds, 0, 7, the number of NAS
  samples, 0.0, the decimation), then for each NAS sample its number and two lines,
  `hdg_fore pitch_fore temp_fore 0.0` and `hdg_aft pitch_aft temp_aft depth_aft`, in the format
  of SAIC's `durip_socket_receiver` **[code]**.
- NAS scaling: heading and pitch are counts / 182.04 degrees, temperature counts / 72.82 − 273 °C,
  depth 0.10783 · counts − 85 m **[code]**.

#### Installing the DM7820 library

*This section written by Claude*

RTD's Linux software for the DM7820 (the kernel driver and `librtd-dm7820`) is not in any apt
repository lamss3 uses, and RTD's licence does not allow it in the tree. On a vehicle with the
board:

1. Get the DM7820 Linux software from RTD (lamss-internal used v03.00.00).
2. Build and load its kernel driver as RTD's README describes.
3. Build `librtd-dm7820` and install it with `dm7820_library.h` and the headers it includes
   under a prefix, for example `lib/librtd-dm7820.so` and `include/` (or
   `include/rtd-dm7820/`).
4. Build lamss3 with that prefix:
   `lamss build -D DM7820_ROOT=<prefix> -D LAMSS_SONAR_DURIP=ON`.

## API

Header `lamss/sonar/durip/durip.h`, namespace `lamss::sonar::durip`; every member of
`DM7820DuripController` is static **[code]**.

| Member | What it does |
|---|---|
| `start()`, `stop()` | open, configure and start the board and power the array on; power it off, stop and close the board **[code]** |
| `set_cfg(cfg)`, `merge_cfg(cfg)` | replace or merge the configuration and apply it: file size in samples, new data directory, gain; returns the applied configuration **[code]** |
| `do_work()` | call regularly: checks for FIFO overflow (and resets the driver on one), writes a file once enough data is buffered **[code]** |
| `signal_new_file(index, aco_path)` | Boost.Signals2 signal after each file **[code]** |
| `signal_nas_data(sample)` | signal for each decimated `NASSample` **[code]** |

Header `lamss/sonar/durip/util.h`, namespace `lamss::sonar::durip` **[code]**:

| Function | What it does |
|---|---|
| `median(c)`, `median_angle(c)` | median; median of angles in radians, unwrapped around the first element **[code]** |
| `wrap_angle_0_2pi(a)`, `wrap_angle_npi_pi(a)` | wrap to [0, 2π) or [−π, π) **[code]** |
| `compute_average_nas_values(...)` | mean of the fore and aft compass medians (heading, pitch), and the array centre's x/y offset from the vehicle along the mean of the array's and vehicle's headings **[code]** |

Tested by `lamss_sonar_durip_util_test` (wrapping, medians across north, averaging, offsets on
the cardinal headings) **[test]**. The driver has no test: it needs the board.

## Behaviour

- Data flows through two levels of buffer: the board's DMA writes ten 10 ms buffers ("L0"); RTD's
  interrupt thread counts completed transfers, and a polling thread copies five of them (50 ms) at
  a time into a queue of "L1" buffers, stamped with the time of the copy minus 50 ms **[code]**.
- `do_work()` waits until the queue holds a file's worth, searches the first buffer for the sync
  words (discarding buffers without one), decodes the samples into the files, emits the signals
  and removes the buffers it consumed **[code]**.
- On the first sample of each file it compares the gain the array reports with the configured
  one, once a second has passed since the gain was set, and only warns on a mismatch **[code]**.

## Known issues and open questions

- The L1 queue is a `std::deque` that the copying thread appends to while `do_work()` reads it
  without the mutex (only erasing takes it); appending can invalidate the iterators in use
  **[code]**. `l0_copy_ready_`, `active_` and `interrupts_` are plain variables shared between
  threads **[code]**.
- The NAS sample time is the time of the L1 buffer being read plus the sample's offset from the
  start of the file, so it is late by 50 ms per buffer already passed **[code]**.
- Pitch is `static_cast<int>` of an unsigned word, so a negative pitch reads as about 360° minus
  its magnitude **[code]**; iDurip's wrapping to [−π, π) hides this, but `NAS<n>.DAT` and
  `DURIP_NAS` show it. Was `int16_t` meant?
- The `NAS<n>.DAT` `fopen` is not checked **[code]**.
- `median_angle` of an empty container dereferences `begin()` **[code]**; iDurip keeps at least
  one sample.
- The minor number (0) is fixed **[code]**: a second board cannot be used.

## History

- From GobySoft/lamss-internal `src/lib/lib_durip`; the header guards and `util.h`'s notice date
  it to 2011 (Toby Schneider). lamss-internal was imported from a shallow clone, so the history
  starts with 2018-09-20 (Supun Randeni), which adds every file; after it, Toby Schneider's focal
  (20.04) build fix (2020-09-29).
- lamss3 port: imported with iDurip; clang-format; `durip_config.proto.in` became
  `lamss/sonar/durip.proto` (package `lamss.sonar`); the driver is built only with the DM7820
  library and the helpers always; namespace `lamss::sonar::durip`; `PI` (3.14159) became an
  exact `pi`; warning fixes, including a check that the acoustic file was created; the array
  offset used the north component of the vehicle's heading for its east component, now fixed and
  unit-tested.
