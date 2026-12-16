# MBAT cruise

*This page written by Claude*

`mbat` simulates the Massachusetts Bay AUV Testbed, centred on the dumping area east of Boston (datum 42.40587 N, 70.5619 W). The ship *Resolution* commands *Macrura*, a Bluefin 21 towing a passive array, over simulated acoustic communications. Macrura dives, loiters and tracks a simulated target, which resolution starts over acomms (`LAMSS_SIMULATE_TARGET`, from Liaison's commander or a test) or which `lm m sim mbat auto_target` runs from launch. This is milestone M1 of the [plan](../../../../core/src/doc/plan/claude/10-milestone-mbat-macrura.md).

## Run it

On Ubuntu 22.04, 24.04 or 26.04, from a clone of lamss3:

```sh
./init.sh                                         # build the lamss tool, install the dependencies
lamss toolbox activate mit gui                    # mit brings autonomy, sonar and virtual_ocean
lamss dependencies install
lamss build
lm m sim mbat                                     # prints the supervisord and goby_liaison addresses
```

Open goby_liaison, which runs on resolution, and select the Map tab. About 30 s after start, macrura dives to 15 m and loiters 200 m around the deploy point (0, 0). Its position on the map is updated each time a status arrives over acomms, every 24 s. With `gui` active and a display, pMarineViewer also shows resolution's MOOS view.

macrura's `sensor_sim` has a goby_liaison too, the third `map:` address: it shows the simulated targets (`tgt_<n>_sim`) where they really are, beside macrura, as the old configuration's sensor_sim pMarineViewer did.

To turn macrura's sonar on, send a deploy command from goby_liaison's Commander: `lamss.autonomy.LAMSS_DEPLOY` with `_rcv_id: 4`, `Sonar { Control: SONAR_CONTROL_ON Process: SONAR_PROCESS_ON }`, and the loiter values above. Within a few minutes the track `macrura_track_0` appears on the map, north-east of macrura.

```sh
lm m status mbat                                  # every process RUNNING
lm m tail mbat -f                                 # follow the logs
lm m stop mbat
```

`lm m sim mbat ci` runs the same cruise twice as fast.

### On the vehicles

*This section written by Claude*

`lm m run` generates and starts one platform's subsystems on the machine it runs on; nothing runs in simulation:

```sh
lm m run mbat --platform resolution
lm m run mbat --platform macrura \
  --set platform.macrura.subsystem.main.component.frontseat.huxley_address=<vehicle computer>
```

On a vehicle's own computer, put the platform and that setting in `.lamss/node.yml` instead ([This machine's settings](../../../../docs/missions/parameters.md#this-machines-settings)), and `lm m run mbat` needs nothing more:

```yaml
platform: macrura
run:
  platform_settings:
    subsystem.main.component.frontseat.huxley_address: <vehicle computer>
```

- **acomms**: each platform's WHOI Micro-Modem (`micromodem`): resolution's on `/dev/ttyUSB0`, with the modem's GPS clock, macrura's on `/dev/ttyUSB3` and unicorn's on `/dev/tty.modem`, the ports of the old configurations. `--set platform.<name>.subsystem.main.component.acomms.serial_port=...` changes one.
- **frontseat**: iFrontSeat_bluefin connects to the Huxley server at the address you give, port 29500.
- **sonar**: iDurip records the array ([`durip`](../../../../sonar/src/doc/missions/components.md#durip)).
- The simulation subsystems (`frontseat_sim`, `sensor_sim`) are left out, and so are the cruise's and fleet's overrides of them.

Not yet tested on a vehicle.

## Test

```sh
lm m test mbat ci                                 # about 6 minutes
```

| Check | Where |
|---|---|
| every subsystem's Goby apps report healthy, and no process exits during the test | `require_app`; `lamss mission test` |
| macrura dives to 15 m, settles for 30 s, then holds 15 ± 2 m inside its loiter for 40 s | test steps 2–4 |
| macrura's `LAMSS_STATUS` reaches resolution over acomms, as a `NODE_REPORT` and a goby `NodeStatus` | step 5 |
| a `LAMSS_DEPLOY` from resolution sends macrura to 25 m | step 6 |
| a `LAMSS_SIMULATE_TARGET` from resolution starts the target in macrura's `sensor_sim` | step 7 |
| with the sonar on, macrura's track reaches resolution | step 8 |
| the track's bearing from macrura is within 20° of the true bearing to the target | `check_track_bearing.py`, after the test |
| macrura reaches at least 3 consecutive waypoints of its loiter clockwise, at 15 ± 2 m throughout | `check_loiter_waypoints.py`, after the test |
| generating the cruise twice gives byte-identical output | `test_mbat_generate.py` |

ctest always runs `lamss_mit_mission_mbat_generate`, and `lamss_mit_mission_mbat_check_loiter_waypoints` tests the waypoint check itself. The mission tests are off by default, to keep CI fast: configuring with `-DLAMSS_MIT_MBAT_MISSION_TESTS=ON` adds `lamss_mit_mission_mbat_ci`, `lamss_mit_mission_mbat_ci_bearing`, `lamss_mit_mission_mbat_ci_waypoints` and `lamss_mit_mission_mbat_two_auv` (below), and `-DLAMSS_MIT_MBAT_REALTIME_TEST=ON` adds `lamss_mit_mission_mbat`, the same test in real time (about 10 minutes).

## Two vehicles

`lm m sim mbat two_auv` adds *Unicorn*, Macrura's sister Bluefin 21 (modem 3). It launches and loiters 600 m east of Macrura, around (600, 0), and gets the third 12 s acomms slot, so each vehicle's status reaches resolution every 36 s. Address a deploy to it with `_rcv_id: 3`.

```sh
lm m test mbat two_auv --test-file mit/src/test/mission_mbat/two_auv.yml   # about 4 minutes
```

The test ([`two_auv.yml`](../../test/mission_mbat/two_auv.yml), ctest `lamss_mit_mission_mbat_two_auv`, with `-DLAMSS_MIT_MBAT_MISSION_TESTS=ON`) checks that both vehicles dive to 15 m, that unicorn loiters around its own deploy point, that both statuses reach resolution, and that a deploy addressed to unicorn sends it to 25 m while macrura stays at 15 m.

## Display Center

*This section written by Claude*

`lm m sim mbat displays` adds the LAMSS Display Center ([`displays`](../../../../gui/src/doc/missions/displays.md), from the `gui` toolbox): resolution serves the page, with its BTR and TLoss plots, and macrura sends its small_uVis track and its beamformer's BTR to it. The variant changes the platforms: [`mit_topside_displays`](../../../missions/platform/topside/mit_topside/mit_topside_displays.py) (resolution's base, `MitTopside`) and [`macrura_displays`](../../../missions/platform/auv/propellor/bluefin21/macrura/macrura_displays.py) (and [`unicorn_displays`](../../../missions/platform/auv/propellor/bluefin21/unicorn/unicorn_displays.py)) name the component as `"displays"`, so `mit` needs `gui` only for this variant; without it generating fails with `no component named 'displays'`.

```sh
lm tb activate mit gui
lm dep install                                    # also Bokeh and websockets from PyPI
lm m sim mbat displays                            # prints `displays: http://localhost:50001/`
```

Open the page and select AUV: macrura's track appears within seconds. Its BTR appears once the sonar is on (a deploy with `Sonar { Control: SONAR_CONTROL_ON Process: SONAR_PROCESS_ON }`). The Topside BTR and TLoss panels stay empty: mbat's acomms carry no BTR (`IN_BTR_DB`), and nothing answers tloss_display's `BELLHOP_REQUEST`s until the `bellhop` variant. `lamss_mit_mission_mbat_generate` checks the variant generates reproducibly when `gui` is active.

## Hybrid UUVs

*This section written by Claude*

`lm m sim mbat spermwhale` and `lm m sim mbat morpheus` put one of the LAMSS hybrid UUVs, which drive with their propellers or glide on their buoyancy, in Macrura's place and acomms slot:

| Platform | Vehicle | Modem |
|---|---|---|
| [`spermwhale`](../../../missions/platform/auv/hybrid/lamss_hybrid/spermwhale/spermwhale.py) | XL hybrid: 24 m hull, twin thrusters, rudders, canards, wings, four trim tanks and a main ballast tank | 5 |
| [`morpheus`](../../../missions/platform/auv/hybrid/lamss_hybrid/morpheus/morpheus.py) | micro hybrid: 0.9 m hull, a propeller, rudders, elevators, wings and fore and aft trim tanks | 6 |

Both are [`lamss_hybrid`](../../../missions/platform/auv/hybrid/lamss_hybrid/lamss_hybrid.py)s: an autonomy [`hybrid`](../../../../autonomy/src/doc/missions/components.md#frontseat_sim-hybrid-uuv) with the same acomms, behaviours, towed array and `sensor_sim` as the Bluefin 21. In `frontseat_sim`, uSimUnderseaVehicle_Vlamss, pControlEngine_Vlamss and pActuatorMap_HybridUUV simulate the vehicle and its autopilot, configured from the files beside each platform (from missions-lamss's `*_XLHybrid` and `*_microHybrid` plugs). pMOOSLink carries its `FRONTSEAT_*` state to main, where iLamssFrontSeat hands it to pLamssMissionManager, and the helm's `DESIRED_*` back. MBAT deploys at a single depth, so both drive with their propellers; a `YOYO` deploy switches `auv_behaviors`' BHV_GlideSlopeSpeed on and the vehicle glides.

```sh
lm m test mbat spermwhale --test-file mit/src/test/mission_mbat/spermwhale.yml
lm m test mbat morpheus --test-file mit/src/test/mission_mbat/morpheus.yml
```

Each test ([`spermwhale.yml`](../../test/mission_mbat/spermwhale.yml), [`morpheus.yml`](../../test/mission_mbat/morpheus.yml)) checks that the vehicle dives to 15 m, holds 15 ± 3 m inside its loiter for 40 s and that its status reaches resolution. Configuring with `-DLAMSS_MIT_MBAT_MISSION_TESTS=ON` registers them with ctest as `lamss_mit_mission_mbat_spermwhale` and `lamss_mit_mission_mbat_morpheus`.

## Ocean model

*This section written by Claude*

`lm m sim mbat hycom` gives every AUV, here macrura, a CTD and an ADCP that sample three days of the HYCOM ocean model for Massachusetts Bay from December 2018: [uSimCTD_OceanModel](../../../../virtual_ocean/src/doc/apps/uSimCTD_OceanModel.md) publishes `CTD_TEMPERATURE`, `CTD_SALINITY` and `CTD_SOUND_VELOCITY`, and [uSimADCP_OceanModel](../../../../virtual_ocean/src/doc/apps/uSimADCP_OceanModel.md) `ADCP_CURRENT_X`, `ADCP_CURRENT_Y` and `ADCP_PROFILE`, at macrura's position. The model's files are in the `lamss-virtual-ocean` bucket and are fetched into the cache on first use (see [environment data](../../../../docs/missions/templates.md#environment-data)).

```sh
lm m test mbat hycom --test-file mit/src/test/mission_mbat/hycom.yml          # about 3 minutes
python3 mit/src/test/mission_mbat/check_ocean_model.py mit/missions/log/mbat_hycom_test
```

The test ([`hycom.yml`](../../test/mission_mbat/hycom.yml)) dives macrura to 15 m; `check_ocean_model.py` then reads macrura's pLogger log and checks that each value was published at least 30 times and lies within wide physical bounds for the bay in winter. Configuring with `-DLAMSS_MIT_MBAT_MISSION_TESTS=ON` registers both with ctest as `lamss_mit_mission_mbat_hycom` and `lamss_mit_mission_mbat_hycom_values`.

## Bellhop

*This section written by Claude*

`lm m sim mbat bellhop` gives Macrura's simulated passive sonar ray acoustics from BELLHOP: `sensor_sim` gains the `bellhop` component (iBellhop), and uSimPassiveSonar asks it for the arrivals from the target to the array instead of using analytic rays alone. iBellhop's environment is Mass Bay's (100 m, the linear winter profile) over a half-space bottom. It needs iBellhop (`netsim-apps`) and `bellhop.exe`, which `virtual_ocean` builds when it finds `gfortran`.

```sh
lm m test mbat bellhop --set warp=2   # the mbat test, about 7 minutes
```

The same test as `mbat ci` passes with it, and the track's bearing is within 1° of the target's (`check_track_bearing.py`). ctest runs it as `lamss_mit_mission_mbat_bellhop` with the other mission tests (`-DLAMSS_MIT_MBAT_MISSION_TESTS=ON`). The acoustic link between vehicle and topside is still Goby's UDP driver here; [`netsim`](#netsim) models it with BELLHOP.

## Netsim

*This section written by Claude*

`lm m sim mbat netsim` sends the acomms through netsim's simulated acoustic network instead of straight from one `pAcommsHandler` to the other, as `netsim_udp` did in `missions-lamss`. Resolution gains a `net_sim` subsystem running netsim_udp, netsim_manager, netsim_goby_moos_gateway, uSimModemNetwork and iBellhop (the [`net_sim` and `bellhop` components](../../../../virtual_ocean/src/doc/missions/components.md#net_sim-and-acomms-netsim)), and both platforms' acomms are the `netsim` implementation: each `pAcommsHandler` sends to netsim_udp, which passes a packet on after the travel time of the strongest BELLHOP ray between the two modems, in Mass Bay's environment. Macrura's iNetSimManager reports its frontseat's position to netsim_manager; resolution holds station at the cruise's `gateway_buoy`, (0, -800), 5 m deep. It needs netsim-apps and `bellhop.exe`, as `bellhop` does.

| Subsystem | Adds |
|---|---|
| `resolution/net_sim` (new, its own MOOSDB) | `net_sim`: netsim_manager, netsim_udp, netsim_goby_moos_gateway, uSimModemNetwork, uTimerScript (resolution's position); `bellhop`: iBellhop |
| `resolution/main` | `acomms` is `netsim`, with `position` set |
| `macrura/main` | `acomms` is `netsim`; iNetSimManager |

```sh
lm m test mbat netsim --test-file mit/src/test/mission_mbat/netsim.yml   # about 2 minutes
```

The test ([`netsim.yml`](../../test/mission_mbat/netsim.yml), ctest `lamss_mit_mission_mbat_netsim` with `-DLAMSS_MIT_MBAT_MISSION_TESTS=ON`) checks that net_sim's Goby apps are healthy, that macrura's position reaches netsim_manager, that netsim answers netsim_udp's impulse requests, that macrura's status reaches resolution and that a deploy from resolution sends macrura to 25 m. Every packet succeeds once its impulse response has rays (`packet_success: ALL_PACKETS_SUCCEED`); `--set platform.resolution.subsystem.net_sim.component.net_sim.packet_success=RANGE_TABLE` with a `range_table` drops them by range instead. Each packet that arrives carries netsim_udp's travel time (`ranging_reply` in `ACOMMS_MODEM_RECEIVE`): 0.54–0.60 s in the test's runs, macrura being 800–900 m from resolution.

## HydroMAN

*This section written by Claude*

`lm m sim mbat hydroman` navigates Macrura with HydroMAN 3, the hydrodynamic model-aided navigation engine. It needs the `hydroman` toolbox, which fetches the private HydroMAN repository when it is built ([`hydroman`](../../../../hydroman/src/doc/index.md)); without it the variant stops with "no component named 'hydroman_client' in the active toolboxes" and everything else here is unchanged.

| Subsystem | Adds |
|---|---|
| `macrura/nav` (new, its own MOOSDB) | `hydroman`: `iHydroMAN_Gateway`, `pHM_BasicModel` with Macrura's model ([`macrura_hydroman_model.txt`](../../../missions/platform/auv/propellor/bluefin21/macrura/macrura_hydroman_model.txt)), `pHM_ModelCalibrator`, `pHM_LBLProcessor`, `pHM_DVLProcessor`, `pHM_SensorFusion`, `pHM_Manager` |
| `macrura/main` | `hydroman_client` (`iHydroMAN_LAMSS`); iFrontSeat no longer publishes `NAV_*` and pLamssMissionManager publishes HydroMAN's solution instead (`navigating_with_hydroman`) |
| `macrura/frontseat_sim` | `dvl_sim` (`uSimDVL`), whose velocities iBackSeatServer sends as `$BFDVL` |

```sh
lm m test mbat hydroman --test-file mit/src/test/mission_mbat/hydroman.yml   # about 2 minutes
```

The test ([`hydroman.yml`](../../test/mission_mbat/hydroman.yml), ctest `lamss_mit_mission_mbat_hydroman` when `hydroman` is active) checks that the nav subsystem's Goby apps are healthy and that Macrura, with `NAV_*` from HydroMAN alone, reports, dives to 15 m and holds its loiter.

### The hybrids with HydroMAN

*This section written by Claude*

`lm m sim mbat spermwhale_hydroman` and `lm m sim mbat morpheus_hydroman` combine the two: the hybrid navigates with HydroMAN 3 as Macrura does in `mbat hydroman` (needs the `hydroman` toolbox). Each vehicle's model ([`spermwhale`](../../../missions/platform/auv/hybrid/lamss_hybrid/spermwhale/hydroman_model.txt), [`morpheus`](../../../missions/platform/auv/hybrid/lamss_hybrid/morpheus/hydroman_model.txt)) is its coefficients from missions-lamss's `pHM3_BasicModel.plug`, keyed by mode (1 propelled, 2 gliding) and actuator id. iHydroMAN_LAMSS forwards the actuators that model uses from `ACTUATOR_DATA` (thruster or propeller rpm, fin and canard angles, trim tank masses) and switches HydroMAN's mode on `GLIDER_MODE`; uSimDVL gives it bottom track through iLamssFrontSeat's `$BFDVL`.

```sh
lm m test mbat spermwhale_hydroman --test-file mit/src/test/mission_mbat/spermwhale_hydroman.yml
lm m test mbat morpheus_hydroman --test-file mit/src/test/mission_mbat/morpheus_hydroman.yml
```

ctest registers them as `lamss_mit_mission_mbat_spermwhale_hydroman` and `_morpheus_hydroman` when `hydroman` is active and `LAMSS_MIT_MBAT_MISSION_TESTS` is on.


## What runs

| Concept | Class | Notes |
|---|---|---|
| Cruise | [`mbat`](../../../missions/cruise/mbat/mbat.py), variant [`ci`](../../../missions/cruise/mbat/mbat_ci.py); [`displays`](#display-center) is a variant of the platforms | datum, `op_box` (±4 km), `gateway_buoy`, `acomms` (`lamss_status`, `lamss_deploy`, `lamss_track`, `lamss_simulate_target`, and `lamss_contact`, `view_point`, `view_polygon`, `view_seglist` for the [map](../../../../gui/src/doc/missions/viewer.md#map-overlays); a 12 s slot each for resolution and macrura, and for unicorn with `two_auv`), `target` (broadband 500–1500 Hz, 1.8 km north-east); `ci` sets `warp` to 2 |
| Fleet | [`mit_bf21`](../../../missions/fleet/mit_bf21/mit_bf21.py), variant [`two_auv`](../../../missions/fleet/mit_bf21/mit_bf21_two_auv.py) | `resolution`, `macrura` (topside `resolution`); `two_auv` adds `unicorn` |
| Platform | [`resolution`](../../../missions/platform/topside/mit_topside/resolution/resolution.py), variant [`netsim`](../../../missions/platform/topside/mit_topside/mit_topside_netsim.py) of its base `MitTopside` | a [`topside`](../../../../core/src/doc/missions/platforms.md) with [`udp` acomms](../../../../core/src/doc/missions/components.md#acomms), modem 1; `netsim` runs the [simulated acoustic network](#netsim) |
| Platform | [`bluefin21`](../../../missions/platform/auv/propellor/bluefin21/bluefin21.py) | MIT's Bluefin 21: a [`propellor`](../../../../autonomy/src/doc/missions/components.md) with the Bluefin frontseat, `udp` acomms, `auv_behaviors` and the [passive sonar](../../../../sonar/src/doc/missions/components.md); in simulation, `frontseat_sim` and `sensor_sim` subsystems |
| Platform | [`macrura`](../../../missions/platform/auv/propellor/bluefin21/macrura/macrura.py), [`unicorn`](../../../missions/platform/auv/propellor/bluefin21/unicorn/unicorn.py) | `bluefin21`s, modems 4 and 3 |
| Component | [`auv_behaviors`](#auv_behaviors) | the pHelmIvP behaviours of macrura and unicorn |
| Environment | [`mass_bay`](../../../missions/environment/atlantic/mass_bay/mass_bay.py), variant [`hycom`](../../../missions/environment/atlantic/mass_bay/mass_bay_hycom.py) | Gulf of Maine bathymetry ([data](../../../missions/environment/atlantic/mass_bay/data/README.md)), 1480 m/s at the surface, 100 m for the acoustics; `hycom` sets `ocean_model` to the HYCOM files `atlantic/mass_bay/hycom/mbat-box-dec2018-3days.nc` (temperature, salinity) and `mbat-dec2018-3days-uv.nc` (currents); its `platform_components` give each AUV the [`ctd_ocean_model` and `adcp_ocean_model`](../../../../virtual_ocean/src/doc/missions/components.md#ocean-model) components on main |

| Subsystem | Processes besides gobyd, MOOSDB, the gateway, goby_coroner, goby_logger, pLogger |
|---|---|
| `resolution_main` | pViewMessage, pAcommsHandler; with `gui`, goby_liaison and pMarineViewer |
| `macrura_main` (and `unicorn_main`) | pViewMessage, pNodeReporter, pLamssMissionManager, pBasicContactMgr, pHelmIvP, iFrontSeat_bluefin, pAcommsHandler, pLamssAEL, pLamssCBF, pLamssBearingTracker, pGeoTracker, pLamssTrackManager; with `gui`, goby_liaison |
| `macrura_frontseat_sim` (and `unicorn_…`) | uMVS_Bluefin, pMarinePID, iBackSeatServer, pEchoVar, uSimGPS, iNoaaBathy |
| `macrura_sensor_sim` (and `unicorn_…`) | uSimTargets, uSimTowedArray, uSimNoiseCovariance, uSimPassiveSonar, sonar_data_cleaner, pMOOSLink; with `gui`, goby_liaison |

## Acomms messages

MIT's messages for the [`acomms`](../../../../core/src/doc/missions/components.md#acomms) component, which a cruise names in `acomms.messages`, are in [`missions/component/acomms/messages/`](../../../missions/component/acomms/messages):

- [`lamss_status`](../../../missions/component/acomms/messages/lamss_status.pb.cfg.j2) is the `missions-lamss` `LAMSS_STATUS` entry, sent every 5 s on demand. Where it is received it posts `LAMSS_STATUS_IN`, `NODE_REPORT`, `<NAME>_NAV_*` and the rest the old topside read. The publishes of the thermocline fields that `lamss.core.LAMSS_STATUS` no longer has are dropped. Its `deploy_mode` and `depth_mode` take the same values as `LAMSS_DEPLOY`'s `Deploy_Mode` and `Depth_Mode`, so every mode the vehicle runs is reported.
- [`lamss_deploy`](../../../missions/component/acomms/messages/lamss_deploy.pb.cfg.j2) carries `lamss.autonomy.LAMSS_DEPLOY` from `LAMSS_DEPLOY_OUT` to the receiver's `LAMSS_DEPLOY_IN`, which `pLamssMissionManager` acts on. A topside queues it to send (`NO_MANIP`); a vehicle only loops its own back (`LOOPBACK`, `NO_QUEUE`), as in `missions-lamss`. `pLamssMissionManager` also sets the startup variables `pInitializer` used to set: `LAT_ORIGIN`, `LONG_ORIGIN`, `OP_BOX` and `SONAR_CONTROL`/`SONAR_PROCESS` `OFF`.
- [`lamss_track`](../../../missions/component/acomms/messages/lamss_track.pb.cfg.j2) carries pLamssTrackManager's `TRACK_REPORT`. Where it is received it posts `LAMSS_TRACK_IN` and `NODE_REPORT`s of the vehicle and of the track (`<vehicle>_track_<n>`, type `track`), so the topside's goby_liaison map shows the track. The vehicle's own `pLamssTrackManager` posts the track as `priority_trk`.

## auv_behaviors

[`auv_behaviors.py`](../../../missions/component/auv_behaviors/auv_behaviors.py): MIT's AUV behaviours for the [`ivp`](../../../../autonomy/src/doc/missions/components.md#ivp) component's pHelmIvP, as `.bhv` plugs. They are the macrura behavior set of `missions-lamss` (mode tree driven by `pLamssMissionManager`), one plug per `missions-lamss` `auv_plugs` file they come from: `bhv_initialize`, `bhv_modes`, `bhv_surface`, the `bhv_deploy_*` and `bhv_prosecute_*` modes, `bhv_drifting`, `bhv_abort`, `bhv_descent`, `bhv_misc`, and the safety plugs `bhv_ops_safety`, `bhv_avoid_obstacles` (from the `missions-lamss` mbat cruise), `bhv_avoid_collision` and `bhv_auv_safety`; the array's `bhv_array_safety` is the `sonar` toolbox's [`passive`](../../../../sonar/src/doc/missions/components.md) component's. The changes from `missions-lamss`:

- The vehicle, topside, `operation_radius`, the cruise's `op_box` and its `gateway_buoy` are filled in.
- Parameters renamed in MOOS-IvP 24.8: `active_grade` is `pwt_grade`, `BHV_Trail`'s `max_range` is `pwt_outer_dist`, and `all_clear_distance` is gone.
- `BHV_AvoidObstacle` is `component.ivp.avoid_obstacle`, `BHV_AvoidObstacleV24` with MOOS-IvP 24.8 or later (its `buffer_dist` is dropped).
- `BHV_ZigZag` is `BHV_LamssZigZag`.

*This paragraph written by Claude*

`glider` (off; on for the hybrid UUVs) adds `glider_slope_speed_loiter` to `bhv_deploy_loiter`: BHV_GlideSlopeSpeed, active in a `YOYO` deploy loiter, which raises `GLIDER_MODE` and is set by `glide` (2–20 m, 5 m off the bottom, four slopes from −11° to 20°, updated by `GLIDER_TRANSIT_YOYO`). `bhv_initialize` then starts `GLIDER_MODE` at `INACTIVE`.

`bhv_ops_safety` reads `cruise.op_box` (a list of `[x, y]` vertices) and `bhv_avoid_obstacles` reads `cruise.gateway_buoy` (`x`, `y`), so a cruise using `auv_behaviors` must set both.

*This paragraph written by Claude*

`bhv_ops_safety`'s BHV_OpRegion takes `OPREGION_UPDATE`, which pLamssMissionManager posts when it follows an `OPERATION_REFERENCE` (`follow_reference`), such as icex20's camp. `inverted_dvl` (off; on for [`icex20`](../../../../icex/src/doc/missions/icex20.md)'s Macrura) sets the behaviours of the same name in `min_altitude`, `deploy_yoyo` and `bottom_following_depth`: the altitude is the range up to the ice, which they keep clear, as missions-lamss's `dvl_ice_track_mode` did.
