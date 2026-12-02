# Irminger cruise

*This page written by Claude*

`irminger` puts the MBAT platforms in the Irminger Sea: *Macrura*, the same [`macrura`](mbat.md#what-runs) Bluefin 21, commanded from the ship *Pelagia* over simulated acoustic communications. It has the same deploy, behaviours and acomms as `mbat`, and starts no sonar target. It is the second cruise of [plan 10](../../../../core/src/doc/plan/claude/10-milestone-mbat-macrura.md)'s M2, which asks that it reuse MBAT's platform classes.

```sh
lamss toolbox activate mit
lm m sim irminger                 # box 3 (default)
lm m sim irminger box1            # box 1
lm m test irminger                # about 6 minutes
```

| Concept | Class | Notes |
|---|---|---|
| Cruise | [`irminger`](../../../missions/cruise/irminger/irminger.py), variant [`box1`](../../../missions/cruise/irminger/irminger_box1.py) | datum 45° N, 35° W (NRL's box 3); `box1` moves it to 60° N, 38° W. `op_box` ±100 km, `gateway_buoy` at (−200, −200), the `mbat` acomms messages and slots |
| Fleet | [`mit_irminger`](../../../missions/fleet/mit_irminger/mit_irminger.py) | `pelagia`, `macrura` (topside `pelagia`) |
| Platform | [`pelagia`](../../../missions/platform/topside/mit_topside/pelagia/pelagia.py) | an [`MitTopside`](../../../missions/platform/topside/mit_topside/mit_topside.py), as Resolution is: `udp` acomms, modem 1 |
| Environment | [`irminger_sea`](../../../missions/environment/atlantic/irminger_sea/irminger_sea.py), variant [`box1`](../../../missions/environment/atlantic/irminger_sea/irminger_sea_box1.py) | ETOPO1 bathymetry for the box from the `lamss-virtual-ocean` bucket (`atlantic/irminger/etopo1/etopo1_bedrock_box3.nc`, or `_box1.nc`), fetched on first use; the grid's depth at the datum for the acoustics (4239 m in box 3, 2992 m in box 1; the old configs used 2785 m for both); 1480 m/s at the surface, rising 0.016 /s with depth; `ocean_model` is the box's EOF sound speed set, which [`svp_ocean_model`](../../../../virtual_ocean/src/doc/missions/components.md#svp_ocean_model) serves (see [below](#sound-speed-from-the-eof-sets)) |

The environment is named `irminger_sea` because concept names are shared across kinds, and the cruise is `irminger`.

## Sound speed from the EOF sets

*This section written by Claude*

As missions-lamss' `eeof` flag did, the environment gives uSVP_OceanModel an empirical EOF (EEOF) set: `ocean_model` is `{kind: EEOF, eof_file: <bucket key>}`, and `irminger_sea` lists `svp_ocean_model` beside `bathymetry`, so Macrura's `frontseat_sim` runs uSVP_OceanModel with iNoaaBathy. It answers `SVP_REQUEST`s with profiles along the path; nothing in the mission asks yet (see the [component](../../../../virtual_ocean/src/doc/missions/components.md#svp_ocean_model)).

| Box | `eof_file` (`atlantic/irminger/eeof/`) | Source |
|---|---|---|
| 3 (default) | `eeof-irminger-box3.nc` | 8 EOFs on 39 depths from public profiles in NRL's box 3 |
| 1 (`box1`) | `eeof_irminger_jul2015.nc` | 8 EOFs on 85 depths from R/V Pelagia's July 2015 CTDs |

The bucket also holds `ar7e-neural-net.nc` (10 EOFs of the AR7E overflow cases) and `tfo_benchmark_sept.nc` (the September 2007 HYCOM benchmarks between boxes 1 and 2). missions-lamss' last `ssp_file.nc` link pointed at the overflow set, not box 3's. An environment variant can choose either by setting `ocean_model.eof_file`.

In `lm m sim irminger` an `SVP_REQUEST` posted on Macrura's `frontseat_sim` was answered with 1509 m/s at the surface and a minimum of 1488 m/s near 1000 m in box 3, and 1484 m/s at the surface and 1476 m/s at 200 m in box 1. With `displays`, Macrura also runs [`eeof_plot`](../../../../gui/src/doc/apps/eeof_plot.md) on the box's set; it plots once something publishes `SOUND_SPEED`.

## HydroMAN

*This section written by Claude*

`lm m sim irminger hydroman` navigates Macrura with HydroMAN 3, as [`mbat hydroman`](mbat.md#hydroman) does: `MacruraHydroMAN` sets its frontseat, mission manager and HydroMAN parameters in its own `overrides`, so it applies to any cruise using Macrura. It needs the `hydroman` toolbox.

## Displays and netsim

*This section written by Claude*

`displays` and `netsim` are variants of `MitTopside` and of Macrura, so they apply to `irminger` as they do to [`mbat`](mbat.md#display-center): `lm m sim irminger displays` serves the Display Center from Pelagia, and `lm m sim irminger netsim` runs `net_sim` on Pelagia, which holds station at irminger's gateway buoy (−200, −200).

## Test

[`irminger.yml`](../../../missions/cruise/irminger/test/irminger.yml) is the `mbat` test without the sonar target. It checks that macrura dives to 15 m and holds its loiter, that its status reaches pelagia over acomms, and that a deploy from pelagia sends it to 25 m. ctest registers it as `lamss_mit_mission_irminger` when `LAMSS_MIT_MBAT_MISSION_TESTS` is on. `lamss_mit_mission_irminger_generate` checks that both boxes generate byte-identically and pick their bathymetry and EOF files, and that only `displays` runs `eeof_plot`, serving stand-in bucket files so it needs no network.
