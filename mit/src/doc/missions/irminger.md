# Irminger cruise

*This page written by Claude*

`irminger` puts the MBAT platforms in the Irminger Sea: *Macrura*, the same [`macrura`](mbat.md#what-runs) Bluefin 21, commanded from the ship *Pelagia* over simulated acoustic communications. It has the same deploy, behaviours and acomms as `mbat`, and starts no sonar target. It is the second cruise of [plan 10](../../../../core/src/doc/plan/claude/10-milestone-mbat-macrura.md)'s M2, which asks that it reuse MBAT's platform classes.

```sh
lamss toolbox activate mit
lm m sim irminger                 # box 3 (default)
lm m sim irminger box1            # box 1
lm m sim irminger overflow        # box 3 with the AR7E overflow EOF set
lm m test irminger                # about 6 minutes
```

| Concept | Class | Notes |
|---|---|---|
| Cruise | [`irminger`](../../../missions/cruise/irminger/irminger.py), variant [`box1`](../../../missions/cruise/irminger/irminger_box1.py) | datum 45° N, 35° W (NRL's box 3); `box1` moves it to 60° N, 38° W. `op_box` ±100 km, `gateway_buoy` at (−200, −200), the `mbat` acomms messages and slots |
| Fleet | [`mit_irminger`](../../../missions/fleet/mit_irminger/mit_irminger.py) | `pelagia`, `macrura` (topside `pelagia`) |
| Platform | [`pelagia`](../../../missions/platform/topside/mit_topside/pelagia/pelagia.py) | an [`MitTopside`](../../../missions/platform/topside/mit_topside/mit_topside.py), as Resolution is: `udp` acomms, modem 1 |
| Environment | [`irminger_sea`](../../../missions/environment/atlantic/irminger_sea/irminger_sea.py), variants [`box1`](../../../missions/environment/atlantic/irminger_sea/irminger_sea_box1.py), [`overflow`](../../../missions/environment/atlantic/irminger_sea/irminger_sea_overflow.py) | ETOPO1 bathymetry for the box from the `lamss-virtual-ocean` bucket (`atlantic/irminger/etopo1/etopo1_bedrock_box3.nc`, or `_box1.nc`), fetched on first use; the grid's depth at the datum for the acoustics (4239 m in box 3, 2992 m in box 1; the old configs used 2785 m for both); 1480 m/s at the surface, rising 0.016 /s with depth; `ocean_model` is the box's EOF sound speed set, which [`svp_ocean_model`](../../../../virtual_ocean/src/doc/missions/components.md#svp_ocean_model) serves (see [below](#sound-speed-from-the-eof-sets)) |

The environment is named `irminger_sea` because concept names are shared across kinds, and the cruise is `irminger`.

## Sound speed from the EOF sets

*This section written by Claude*

As missions-lamss' `eeof` flag did, the environment gives uSVP_OceanModel an empirical EOF (EEOF) set: `ocean_model` is `{kind: EEOF, eof_file: <bucket key>}`. missions-lamss ran uSVP_OceanModel in the MOOS community of the programs that asked it for profiles, so `irminger_sea` lists [`svp_ocean_model`](../../../../virtual_ocean/src/doc/missions/components.md#svp_ocean_model) and a `bathymetry` of its own in `subsystem_components` for `sensor_sim` and `net_sim`. There uSimPassiveSonar (Macrura) and, with `netsim`, uSimModemNetwork (Pelagia) ask for the profile between source and receiver every 25 s, with 250 m range and 20 m depth steps (the old `SVP_UPDATE_INTERVAL`, `SVP_RANGE_RESOLUTION` and `SVP_DEPTH_RESOLUTION`), and pass it to iBellhop with their ray-trace requests.

| Variant | `eof_file` (`atlantic/irminger/eeof/`) | Source |
|---|---|---|
| default (box 3) | `eeof-irminger-box3.nc` | 8 EOFs on 39 depths from public profiles in NRL's box 3 |
| `box1` | `eeof_irminger_jul2015.nc` | 8 EOFs on 85 depths from R/V Pelagia's July 2015 CTDs |
| `overflow` (box 3) | `ar7e-neural-net.nc` | 10 EOFs for the AR7E overflow cases |

missions-lamss chose the set with a link, `data/environment/ssp_file.nc`. It pointed at box 3's set from March to November 2021 and again in "original Henrik config" (December 2021); the AR7E overflow set came in with the overflow test cases of December 2021 and is what the link names at missions-lamss' HEAD. Box 3's own set matches the cruise's box 3 bathymetry and datum, so it is the default and `overflow` gives the other; the link never named the box 1 set, which `box1` uses because it is that box's. `tfo_benchmark_sept.nc` (the September 2007 HYCOM benchmarks between boxes 1 and 2) is also in the bucket: `--set environment.ocean_model.eof_file=atlantic/irminger/eeof/tfo_benchmark_sept.nc` uses it.

In box 3 the set gives 1509 m/s at the surface and a minimum of 1488 m/s near 1000 m; in box 1, 1484 m/s at the surface and 1476 m/s at 200 m. `lm m sim irminger bellhop` with a simulated target and the sonar on showed uSimPassiveSonar's requests answered and their profiles in its `BELLHOP_REQUEST`s; `lm m sim irminger netsim` showed the same for uSimModemNetwork.

With `displays`, Macrura also runs [`eeof_plot`](../../../../gui/src/doc/apps/eeof_plot.md) on the set. It plots a sound speed at the vehicle (`SOUND_SPEED` or `CTD_SOUND_VELOCITY`), which this environment does not simulate: missions-lamss took it from iBellhop's background profile, and lamss3's CTD simulator does not read EEOF sets.

## HydroMAN

*This section written by Claude*

`lm m sim irminger hydroman` navigates Macrura with HydroMAN 3, as [`mbat hydroman`](mbat.md#hydroman) does: `MacruraHydroMAN` sets its frontseat, mission manager and HydroMAN parameters in its own `overrides`, so it applies to any cruise using Macrura. It needs the `hydroman` toolbox.

## Displays and netsim

*This section written by Claude*

`displays` and `netsim` are variants of `MitTopside` and of Macrura, so they apply to `irminger` as they do to [`mbat`](mbat.md#display-center): `lm m sim irminger displays` serves the Display Center from Pelagia, and `lm m sim irminger netsim` runs `net_sim` on Pelagia, which holds station at irminger's gateway buoy (−200, −200).

## Test

[`irminger.yml`](../../../missions/cruise/irminger/test/irminger.yml) is the `mbat` test without the sonar target. It checks that macrura dives to 15 m and holds its loiter, that its status reaches pelagia over acomms, and that a deploy from pelagia sends it to 25 m. ctest registers it as `lamss_mit_mission_irminger` when `LAMSS_MIT_MBAT_MISSION_TESTS` is on. `lamss_mit_mission_irminger_generate` checks that the variants generate byte-identically and pick their bathymetry and EOF files, that uSVP_OceanModel and the SVP requests are in `sensor_sim` (and `net_sim` with `netsim`), and that only `displays` runs `eeof_plot`, serving stand-in bucket files so it needs no network.
