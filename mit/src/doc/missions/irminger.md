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
| Environment | [`irminger_sea`](../../../missions/environment/atlantic/irminger_sea/irminger_sea.py), variant [`box1`](../../../missions/environment/atlantic/irminger_sea/irminger_sea_box1.py) | ETOPO1 bathymetry for the box from the `lamss-virtual-ocean` bucket (`atlantic/irminger/etopo1/etopo1_bedrock_box3.nc`, or `_box1.nc`), fetched on first use; the grid's depth at the datum for the acoustics (4239 m in box 3, 2992 m in box 1; the old configs used 2785 m for both); 1480 m/s at the surface, rising 0.016 /s with depth |

The environment is named `irminger_sea` because concept names are shared across kinds, and the cruise is `irminger`.

The bucket also holds the old cruise's EOF sound speed sets (`atlantic/irminger/eeof/`: box 1 from R/V Pelagia's July 2015 transect, box 3, the AR7E overflow cases and the September 2007 HYCOM benchmarks). Nothing uses them yet: they are inputs for uSVP_OceanModel's `EEOF` mode and the Display Center's `eeof_plot`, neither of which is configured for this cruise.

## HydroMAN

*This section written by Claude*

`lm m sim irminger hydroman` navigates Macrura with HydroMAN 3, as [`mbat hydroman`](mbat.md#hydroman) does: `MacruraHydroMAN` sets its frontseat, mission manager and HydroMAN parameters in its own `overrides`, so it applies to any cruise using Macrura. It needs the `hydroman` toolbox.

## Displays and netsim

*This section written by Claude*

`displays` and `netsim` are variants of `MitTopside` and of Macrura, so they apply to `irminger` as they do to [`mbat`](mbat.md#display-center): `lm m sim irminger displays` serves the Display Center from Pelagia, and `lm m sim irminger netsim` runs `net_sim` on Pelagia, which holds station at irminger's gateway buoy (−200, −200).

## Test

[`irminger.yml`](../../../missions/cruise/irminger/test/irminger.yml) is the `mbat` test without the sonar target. It checks that macrura dives to 15 m and holds its loiter, that its status reaches pelagia over acomms, and that a deploy from pelagia sends it to 25 m. ctest registers it as `lamss_mit_mission_irminger` when `LAMSS_MIT_MBAT_MISSION_TESTS` is on. `lamss_mit_mission_irminger_generate` checks that both boxes generate byte-identically and pick their bathymetry file, serving stand-in bucket files so it needs no network.
