# Milestone M1: Macrura in MBAT simulation

*This document written by Claude*

The first end-to-end target from the [core plan](../core.md): "Add the basic Macrura mission in MBAT". This document fixes exactly what "basic" means, what has to be ported to get there, and how success is measured. M2 (MBAT variants) and M3 (ICEX20) are sketched at the end.

## Definition

`lm m sim mbat` on one Ubuntu 24.04 machine launches, under one `supervisord`:

- **topside** (`resolution`): gobyd, goby_logger, goby_coroner, goby_liaison and pMarineViewer (the viewer component, when `gui` is active), MOOSDB + `lamss_goby_moos_gateway` (transition), pAcommsHandler (netsim UDP driver), pViewMessage, pGateway (ship nav), iNoaaBathy, uSimCTD, iBellhop (netsim).
- **macrura/main**: MOOSDB, pLamssMissionManager, pLamssTrackManager, pBasicContactMgr, pHelmIvP + LAMSS behaviors, pAcommsHandler, iFrontSeat_bluefin (Goby3 Bluefin frontseat driver in sim mode), pViewMessage, iBellhop, pTetraHoming, the passive chain (pLamssCBF, pLamssBearingTracker, pLamssAEL, pGeoTracker), pMOOSLink to the sim subsystems (transition).
- **macrura/frontseat_sim**: MOOSDB, uMVS_Bluefin, pMarinePID, uSimGPS, uSimDVL, uSimPhinsINS, iBackSeatServer, iNoaaBathy.
- **macrura/sensor_sim**: MOOSDB, uSimTargets, uSimTowedArray, uSimPassiveSonar, uSimNoiseCovariance, uSimCTD, uSimAcoBeaconRngBrg, iBellhop.
- **netsim** (`topside/net_sim`, optional for M1): netsim_manager, netsim_udp, netsim_goby_moos_gateway, uSimModemNetwork. Without it, the acomms step uses Goby3's UDP driver directly between the two `pAcommsHandler`s.

This is the `macrura-hydroman-durip-mbat.sh` scenario of today **minus** `hydroman_ext` (HydroMAN 3, see M2), `nav_stub` and the Python display servers (`lamss_dc`, `btr_plot`, `tloss_display`), which become the first M2 variants. Every community also has the health listener, logging and `pLogger` (transition).

```mermaid
flowchart TB
  subgraph host [one machine, one supervisord]
    subgraph topside [resolution: topside]
      tg[gobyd] --- tgw[goby_moos_gateway] --- tdb[(MOOSDB)]
      tdb --- pah_t[pAcommsHandler] --- pmv[pMarineViewer]
    end
    subgraph netsim [netsim]
      nm[netsim_manager] --- nudp[netsim_udp] --- usmn[uSimModemNetwork]
    end
    subgraph main [macrura: main]
      mdb[(MOOSDB)] --- mm[pLamssMissionManager] --- helm[pHelmIvP]
      mdb --- pah_m[pAcommsHandler]
      mdb --- fs[iFrontSeat_bluefin]
      mdb --- cbf[pLamssCBF → BearingTracker → AEL → GeoTracker]
    end
    subgraph fss [macrura: frontseat_sim]
      fdb[(MOOSDB)] --- umvs[uMVS_Bluefin] --- pid[pMarinePID] --- bss[iBackSeatServer]
    end
    subgraph sss [macrura: sensor_sim]
      sdb[(MOOSDB)] --- usps[uSimPassiveSonar] --- usta[uSimTowedArray]
    end
    pah_t <-. acoustic link via netsim .-> pah_m
    fs <-- TCP --> bss
    mdb <-. pMOOSLink .-> sdb
  end
```

## Port list for M1

Only these move before M1; everything else waits.

| Toolbox | Apps / libs | Lines (approx.) |
|---|---|---|
| core | `lamss_core_protobuf` (status, view, header, nav, options), gateway plugin, `pViewMessage`, health listener, `lamss.mission`, templates for gobyd/logger/coroner/MOOSDB/pLogger/gateway | ~2k C++ + Python |
| autonomy | `pLamssMissionManager`, Goby3 Bluefin frontseat config, `uMVS_Bluefin`, `pGateway`, `pTetraHoming`, behaviors: SmartYoyo, MaintainBearing, WiggleTail, RaceTrack, ZigZag, MinAltitude, ConstantBuoyancy, ConstantAltitude, OptAcommsDepth | ~15k |
| sonar | `pLamssCBF`, `pLamssBearingTracker`, `pLamssAEL`, `pGeoTracker`, `pLamssTrackManager` + `lib_track`, durip array geometry | ~6k |
| virtual_ocean | `iNoaaBathy`, `uSimCTD`, `uSimGPS`, `uSimDVL`, `uSimPhinsINS`, `uSimPassiveSonar`, `uSimTowedArray`, `uSimNoiseCovariance`, `uSimTargets`, `uSimAcoBeaconRngBrg`, `uSimModemNetwork`, `iNetSimManager`, `henrik_util` acoustics subset | ~19k |
| mit | MBAT environment (bathy + CTD from `cruise/mbat/data`, served from S3) | data |
| mit | `mbat` cruise, `mit_bf21` fleet, `macrura` + `resolution` platforms, `data/acomms` DCCL configs | Python + data |
| gui | viewer component (goby_liaison, pMarineViewer); optional, the automated test runs without it | templates |

Stock MOOS-IvP (`pHelmIvP`, `pMarinePID`, `pBasicContactMgr`, `pMarineViewer`, `pLogger`, `uXMS`, `MOOSDB`) and Goby3/netsim apps come from packages.

## Steps

```mermaid
flowchart LR
  s1[1 topside only:<br/>gobyd + liaison + MOOSDB + gateway] --> s2[2 + macrura main<br/>mission manager + helm + frontseat_sim] --> s3[3 + acomms<br/>netsim + pAcommsHandler both sides] --> s4[4 + passive sonar<br/>sensor_sim + chain] --> s5[5 ci variant in CI]
```

1. **Topside only**: proves the framework, supervisord output, gateway plugin build, and the core protos. Liaison shows the topside platform.

   *This section written by Claude*

   Status: the framework half is done with `core`'s `example` cruise (a topside with gobyd, MOOSDB, the gateway, goby_logger, goby_coroner, pViewMessage and, with `gui` active, goby_liaison; see [06](06-missions-framework.md#implementation-plan)). The `mit` toolbox now adds the `mass_bay` environment (flat 100 m until `iNoaaBathy` reads the MBAT data), the `resolution` topside, the `mit_bf21` fleet and the `mbat` cruise; `lm m sim mbat` runs the topside and `lamss_mit_mission_mbat` checks its Goby apps are healthy ([page](../../../../../mit/src/doc/missions/mbat.md)).

2. **Macrura main + frontseat_sim**: the vehicle drives a LOITER at 15 m / 1.8 m/s (the `mbat` deploy defaults) in `uMVS_Bluefin`; pMarineViewer shows it; the mission manager transitions `DEPLOY`.

   *This section written by Claude*

   Status: done. `autonomy` has the `propellor` and `bluefin21` platforms with the `mission_manager`, `ivp` (the macrura behavior set), Bluefin `frontseat` and `frontseat_sim` components, `iBackSeatServer` ported for the latter; `virtual_ocean` has `gps_sim` and `bathymetry`; `core` has `node_report` (pNodeReporter until `lamss_node_report`). The test checks macrura reaches 15 m. iNoaaBathy reads the Gulf of Maine grid, kept in `mit` since it is under 1 MB. Liaison's map (goby3 3.6.1+60) shows a vehicle from Goby `NodeStatus`, which the gateway plugin now publishes from `NODE_REPORT`.
3. **Acomms**: topside sends `LAMSS_DEPLOY` over netsim, vehicle replies with `LAMSS_STATUS`; `pViewMessage` carries the op box.

   *This section written by Claude*

   Status: done over UDP rather than netsim. `core`'s `acomms` component runs `pAcommsHandler` with `DRIVER_UDP` and the cruise's MAC slots and messages (`lamss_status` from `core`, `lamss_deploy` from `autonomy`, ported from `missions-lamss`), and replaces `pInitializer` with Goby initializers. The test checks macrura's status reaches resolution (and its Liaison map) and that a `LAMSS_DEPLOY` from resolution sends macrura to 25 m. The netsim implementation of `acomms` is M2's `netsim` variant; `pViewMessage` drawing the op box is not checked yet.

   *This section written by Claude*

   The `view_point`, `view_polygon`, `view_seglist` and `lamss_contact` messages now carry macrura's next waypoint, helm drawings and contact bearings to resolution, where the gateway plugin publishes them as map features for Liaison; in an `mbat auto_target` simulation with goby3 3.7.0+18 the waypoint, the helm polygons and the contact bearing rays reached resolution's map. No mission test checks them yet.
4. **Passive sonar**: `uSimTargets` + `uSimPassiveSonar` produce BTR, the chain produces a track, `pLamssTrackManager` publishes a contact report to topside.

   *This section written by Claude*

   Status: done with analytic ray tracing (`rap_acoustics`) instead of iBellhop. macrura gets a `sensor_sim` subsystem (`targets`, `passive_sonar_sim`, and `moos_link` to main) and the `sonar` `passive` chain on main; `lamss_track` carries `TRACK_REPORT` to the topside, where the track appears as a `NODE_REPORT` and on Liaison's map. The cruise's target is a broadband source at 500–1500 Hz, 1.8 km out: the `missions-lamss` target values (2–3 kHz tones, 5.4 km) were outside the DURIP chain's band and were not what the old topside ran (targets were created by an operator). uSimPassiveSonar crashed without `ray_acoustics` (contacts were only registered for Bellhop) and is fixed. iBellhop acoustics are a later item (below).
5. **Smoke variant**: single AUV, flat-bottom synthetic environment, `warp=10`, 5 simulated minutes, assertions on supervisord state and on the `.goby` log (mission state reached `DEPLOY`, at least one `LAMSS_STATUS` received topside, at least one track). Runs in CI on every PR.

   *This section written by Claude*

   Status: done, with the `mass_bay` environment rather than a synthetic one (its grid is in the repository). The `ci` variant sets `warp` to 2, and the whole test (all of M1's steps) takes about 6 minutes. uSimPassiveSonar is the limit: at warp 10 it made 85% of its frames locally, and at warp 5 on CI (four shared cores) 55%, after which the bearing tracker held a stale bearing and the track was 48° off. With `-DLAMSS_MIT_MBAT_MISSION_TESTS=ON` ctest runs it with the bearing and waypoint checks; the real-time test is `-DLAMSS_MIT_MBAT_REALTIME_TEST=ON`. Under warp, pLamssMissionManager aborted the deploy at once, because it compared MOOS's warped clock with a navigation timestamp on another clock; fixed. `lamss mission test` now fails a test during which a process exited, and goby_liaison's commander offers the cruise's `commands` (`LAMSS_DEPLOY` for mbat).

## Acceptance

| Check | How |
|---|---|
| All processes `RUNNING` after 60 s | `supervisorctl status` |
| Vehicle follows the deploy command (automated) | A ctest-registered script replays the `.goby` log and asserts that Macrura reaches the first loiter waypoints in order and holds depth within ±2 m of the commanded 15 m after settling; this is the M1 gate |
| Acoustic link works both ways | `goby_logger` shows ≥1 `LAMSS_DEPLOY` received on macrura and ≥1 `LAMSS_STATUS` on topside |
| Sonar chain produces a track | `pLamssTrackManager` publishes a track with bearing within 10° of truth |
| Reproducible | `lm m generate mbat` output is byte-identical across two runs (no timestamps in configs) |
| Documented | `mit/src/doc/mbat.md` walks a new user through install → `lm m sim mbat` in under a page |

*This section written by Claude*

Status of the checks above, all in `lamss_mit_mission_mbat_ci` unless noted:

| Check | Status |
|---|---|
| All processes `RUNNING` | the fixture waits for every process `RUNNING`; the test fails if any exits during it |
| Vehicle follows the deploy command | macrura settles at 15 m, then holds 15 ± 2 m within ±300 m of the deploy point for 40 s (count-0 expectations), and dives to 25 m on a deploy from resolution. `lamss_mit_mission_mbat_ci_waypoints` replays macrura's log and checks it reaches at least 3 consecutive waypoints of the 200 m, 6-point loiter clockwise (the sonar deploy's direction), within 25 m of each, holding 15 ± 2 m from the first to the last; runs have reached 4 to 6 |
| Acoustic link both ways | `LAMSS_STATUS` (as `NODE_REPORT` and goby `NodeStatus`) at resolution; `LAMSS_DEPLOY` acted on by macrura |
| Sonar chain produces a track | a track `NODE_REPORT` at resolution; `lamss_mit_mission_mbat_ci_bearing` checks its bearing is within 20° of the truth, not 10°: the errors seen were +1.6° at warp 1, +0.5° to +12.7° at warp 5 and +20° at warp 10 locally. The track is a bearings-only fit from a 200 m loiter, so its range (about 3 km for a target at 1.8 km) and speed are poor, and the bearing from macrura to it drifts as the target crosses; only the bearing is checked |
| Reproducible | `lamss_mit_mission_mbat_generate`: two generations of `mbat` and of `mbat ci` are byte-identical |
| Documented | [`mit/src/doc/missions/mbat.md`](../../../../../mit/src/doc/missions/mbat.md) |

*This section written by Claude*

CI does not run the mbat mission tests for now: `lamss_mit_mission_mbat_ci` (with its `_bearing` and `_waypoints` checks, about 6 minutes) and `lamss_mit_mission_mbat_two_auv` (about 4), each held alone by the `lamss_mit_sonar_sim` lock, dominated every `build-all` job. `-DLAMSS_MIT_MBAT_MISSION_TESTS=ON` runs them. To do: turn them back on by default once the mission tests are faster, for example by running uSimPassiveSonar at a higher warp, shortening the settle and loiter waits, or giving them a CI job of their own.

*This section written by Claude*

The `build-all` jobs still leave them off; four `mission-*` CI jobs build with `-DLAMSS_MIT_MBAT_MISSION_TESTS=ON` and each runs one group of the mission tests ([`.circleci/README.md`](../../../../../.circleci/README.md)). The hybrid, hycom and irminger tests run at warp 2 in ctest, as the `ci` variant does (about 25–40% shorter); `two_auv` (two uSimPassiveSonars) and `netsim` stay at real time.

## M2: MBAT variants

Each variant is a `@variant` class and a CI `generate` check (not all run in CI):

| Variant | Adds |
|---|---|
| `hydroman` | needs the `hydroman` toolbox active: `iHydroMAN_LAMSS`, `iHydroMAN_PHINS` on main, `nav` subsystem running HydroMAN 3 (`pHM3_BasicModel`, `pHM3_VelProcessor`, `iHydroMAN_Gateway`, `pHM_*`) |
| `hybrid` | `uSimUnderseaVehicle_Vlamss` + actuator map + control engine, `iLamssFrontSeat`, `pFrontSeatData`, glideslope domain, `BHV_GlideSlopeSpeed` |
| `hycom` | `uSVP_OceanModel`, `uSimCTD_OceanModel`, `uSimADCP_OceanModel` (three apps, not merged) with the HYCOM environment: `atlantic/mass_bay/hycom/` in the `lamss-virtual-ocean` bucket, fetched by `lm m` ([09](09-toolboxes.md#virtual_ocean)) |
| `two_auv` | adds `unicorn` (modem 3) to the fleet; MAC slot table grows |
| `displays` | needs the `gui` toolbox active: LAMSS Display Center with `btr_plot`, `tloss_display`, `eeof_plot`, `small_uVis`, as they are (pymoos on the subsystems' MOOSDBs); Goby3 groups in Phase 4 |
| `bellhop` | iBellhop (netsim) in `sensor_sim` answering uSimPassiveSonar's `BELLHOP_REQUEST`s with eigenray tables for the Mass Bay environment, with `passive_sonar_sim.bellhop` on; and in `topside/net_sim` for the acoustic link (from the old configs' `iBellhop` blocks) |
| `hybrid_hydroman` | the combination of `hybrid` and `hydroman`, defined as its own variant file |
| `runtime` (not a variant, `lm m run`) | `hw_modem` serial ports, `iFrontSeat_bluefin` against the real vehicle, `iDurip` |

M2 is done when `irminger` is also expressed as a cruise reusing the same platform classes.

*This section written by Claude*

Order of the remaining M2 work (2026-12-01): `hybrid` then `hybrid_hydroman`; environment data fetching from the bucket, then `hycom`; `displays`; `irminger` (perhaps on the global HYCOM files); `runtime`.

*This section written by Claude*

Status:

| Variant | Status |
|---|---|
| `irminger` | done: the `irminger` cruise reuses MBAT's `macrura` with a new topside, `pelagia` (modem 1), in the `irminger_sea` environment (NRL's box 3 by default, `box1` as a variant of both cruise and environment), whose ETOPO1 bathymetry is in the `lamss-virtual-ocean` bucket and gives each box's water depth (4239 m, 2992 m) (`atlantic/irminger/`). Its `ocean_model` is the box's old EOF sound speed set (`eeof-irminger-box3.nc`, `box1`: `eeof_irminger_jul2015.nc`, `overflow`: the AR7E overflow set that missions-lamss' HEAD links), which uSVP_OceanModel (`virtual_ocean`'s `svp_ocean_model`) serves as profiles along a path. As in missions-lamss it runs, with an iNoaaBathy, in its requesters' community (the environment's new `subsystem_components`): uSimPassiveSonar in Macrura's `sensor_sim` and uSimModemNetwork in Pelagia's `net_sim` ask every 25 s and pass the profiles to iBellhop (box 3: 1509 m/s at the surface, 1488 m/s near 1000 m); both checked in a run. `lamss_mit_mission_irminger` (with `LAMSS_MIT_MBAT_MISSION_TESTS`) runs the `mbat` test without the target. `pelagia` and `resolution` share the base `MitTopside`, whose `displays` and `netsim` variants apply to both. With it, M2's closing condition is met. |
| `two_auv` | done. `unicorn` (modem 3) and `macrura` are both `mit_bluefin21` platforms, which hold the towed array, acomms and `sensor_sim` that the two share, as in the old `auv/macrura` and `auv/unicorn` configs. The fleet variant launches unicorn and its initial loiter 600 m east of macrura's; the cruise variant adds its 12 s slot. `lamss_mit_mission_mbat_two_auv` (real time, about 4 minutes) checks both vehicles dive and report to resolution, and that a deploy addressed to unicorn moves only unicorn. |
| `displays` | done, without `tda_plot` (adaptive); `eeof_plot` runs on vehicles when the environment's `ocean_model` is an EEOF set (`irminger displays`); it and `small_uVis` read the sound speed at the vehicle from `CTD_SOUND_VELOCITY` (uSimCTD_OceanModel) as well as `SOUND_SPEED` (missions-lamss' iBellhop background profile), and Irminger simulates neither. The `gui` toolbox's [`displays`](../../../../../gui/src/doc/missions/displays.md) component runs the lamss-shared Display Center unconverted (pymoos, built from the vendored python-moos against apt libMOOS and pybind11; Bokeh 3.9.2 and websockets 15 in a pinned venv from `lamss_display_venv`): `lamssDC_server`, `btr_plot` and `tloss_display` on resolution, `small_uVis` and `btr_plot` of `BEAM_DATA` on macrura in simulation. Ports come from the `http` range and `lm m sim` prints the page. In a run the page showed macrura's track and, with the sonar on, its BTR; the topside BTR and TLoss stay empty until acomms carry a BTR and `bellhop` answers `BELLHOP_REQUEST`. `lamss_gui_display_center` tests the server's relaying (skipped without the venv) and `lamss_mit_mission_mbat_generate` the variant. |
| `hycom` | CTD and ADCP done: `mass_bay`'s `hycom` variant sets `ocean_model` to two HYCOM files (December 2018, 3 days) in the `lamss-virtual-ocean` bucket, fetched by the `ocean_data` filter; the variant also lists uSimCTD_OceanModel and uSimADCP_OceanModel in its `platform_components`, so they run on every AUV's main in that environment. `lamss_mit_mission_mbat_hycom` and `_values` (off in CI; `LAMSS_MIT_MBAT_MISSION_TESTS`) check the values in macrura's pLogger log: 8.4 °C, 32.75 psu, 1481 m/s, currents under 5 cm/s at 0–15 m. uSVP_OceanModel runs in `irminger` (EEOF); its `svp_ocean_model` component also takes a HYCOM `ocean_model`, which `hycom` does not use yet. |
| `bellhop` | done for the sonar: iBellhop in Macrura's `sensor_sim` with `passive_sonar_sim.bellhop` on, its environment from the cruise's; `bellhop.exe` and `toasc.exe` built from the Acoustics Toolbox's BELLHOP sources, carried in `virtual_ocean/src/thirdparty/at` (two fixes: 1024-character file roots, and `ReduceStep2D`'s step `INTENT(INOUT)`, without which gfortran 13 builds a BELLHOP whose rays never advance). The mbat test passes with it (track bearing within 1°). The acoustic link through netsim is the `netsim` variant. |
| `netsim` | done: the acoustic link through netsim, a variant of its own so that `udp` acomms stay the default. Resolution gains a `net_sim` subsystem (netsim_manager, netsim_udp, netsim_goby_moos_gateway, uSimModemNetwork and iBellhop, from the old `topside/net_sim`), and both platforms' acomms are `virtual_ocean`'s `netsim` implementation: `pAcommsHandler`'s UDP driver sends to netsim_udp on an allocated port, and macrura's iNetSimManager reports its `NODE_REPORT` to netsim_manager; resolution holds station at the gateway buoy. netsim_udp delivers each packet after the travel time of the strongest BELLHOP ray (0.54–0.60 s from about 800 m). `lamss_mit_mission_mbat_netsim` (real time, about 2 minutes) checks macrura's status reaches resolution and a deploy reaches macrura through it. Not ported: the 25 kHz listen modem (`netsim_udp_25kHz`), the ICEX modems and range tables, the `gps_out` serial ports and the `modem_performance` (MPP) options. |
| `hybrid` | done as two variants, `spermwhale` (the XL hybrid, modem 5) and `morpheus` (the micro hybrid, modem 6), each replacing macrura and its acomms slot. Ported: `hybrid_uuv_frontseat.proto`, supun_util, BHV_GlideSlopeSpeed, pControlEngine_Vlamss, pActuatorMap_HybridUUV, uSimUnderseaVehicle_Vlamss, pFrontSeatData, iLamssFrontSeat. autonomy's `hybrid` platform and `lamss_frontseat`/`hybrid_sim` components; mit's `lamss_hybrid` with each vehicle's hull, actuator map and gains from the old XLHybrid/microHybrid plugs. Both drive with their propellers on MBAT's single-depth deploy; gliding (BHV_GlideSlopeSpeed on a `YOYO` deploy) is configured but not yet tested. `lamss_mit_mission_mbat_spermwhale` and `_morpheus` (off in CI) pass: the dive to 15 m takes 78 s and 64 s, then each holds 15 ± 3 m inside its loiter. |
| `runtime` | `iDurip` done: lib_durip and iDurip are in `sonar`, built only where RTD's DM7820 library is installed (`LAMSS_SONAR_DURIP`), with the compass averaging always built and unit-tested; the `run_only` `durip` component is in the mit Bluefin 21's `run_components`, so `lm m run` on macrura or unicorn starts iDurip and simulation does not. Not run against the array: CI and development machines have no DM7820. `hw_modem` and `iFrontSeat_bluefin` are configured: each platform's acomms are `by_mode(sim=udp, run=micromodem)` with the old configurations' serial ports, and the Bluefin frontseat takes the vehicle computer's address from `--set` (port 29500, `BFCTL_TRIGGER`); `lm m run` generates every mbat platform. Not yet run on a vehicle or with a modem attached. |
| `hydroman` | done (needs the `hydroman` toolbox). Macrura gains a `nav` subsystem running HydroMAN 3, `iHydroMAN_LAMSS` on main and `uSimDVL` in `frontseat_sim`; iFrontSeat stops publishing `NAV_*` and the mission manager publishes HydroMAN's solution. `lamss_mit_mission_mbat_hydroman` (registered only when `hydroman` is active, about 2 minutes) checks that Macrura, navigating on HydroMAN alone, dives to 15 m and holds its loiter. Built at HydroMAN `ad303df` (2025-07-14). |
| `hybrid_hydroman` | done as `spermwhale_hydroman` and `morpheus_hydroman` (need the `hydroman` toolbox): each hybrid navigates with HydroMAN 3 in a `nav` subsystem, with its model from missions-lamss's `pHM3_BasicModel.plug`. iHydroMAN_LAMSS forwards the actuators each mode's model has (`hybrid_actuators`) and the propelled or gliding mode; uSimDVL gives bottom track. Both tests pass (dive 77 s and 65 s, then hold 15 ± 3 m inside the loiter) with HydroMAN's solution within 0.7 m of the simulator's and no pHM_BasicModel errors. |

## M3: ICEX20

`icex20` cruise: `sea_dragon` topside, `hydrohole` mooring, macrura under the ice with `dvl_ice_track_mode` and its op region following the camp (MOOS-IvP's `BHV_OpRegion` now replaces its polygon on update, which was all `BHV_OpRegion_ICEX` changed), `uSimICEXMotion` ice drift, the hydrophone `iSerialNMEA`/`iNetSimManager` set, `netsim_udp` acomms, HydroMAN 3 through the `hydroman` toolbox's variant (the internal toolbox the 2020 scenario used is not ported), and the native Goby3 `lamss_icex_tracker`/`optimizer`/`buoy_multiplexer` plus `goby_liaison_icex` on topside. Requires the `icex` submodule and the native Goby3 ICEX apps compiling ([09](09-toolboxes.md#icex)). The `arctic` cruise is not ported.

## M5: cruise data replay

*This section written by Claude*

`lm m replay mbat test_2016` plays Macrura's dive of 15 February 2016 from its all-MOOS logs, with `sikuliak` as the topside: map and mission states only, as no sonar data was logged. `lm m replay mbat sea_test_2019` plays Macrura's dives of 12 December 2019 (same vehicle, same `resolution` topside, same modem ids as this cruise) onto the Liaison maps, and re-runs the bearing tracker and track manager on the recorded beam data. `lm m replay icex20 <session>` does the same for the ICEX 2020 sessions, with the tracker and optimizer. Defined in [12-cruise-data-replay](12-cruise-data-replay.md).
