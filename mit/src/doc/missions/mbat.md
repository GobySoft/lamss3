# MBAT cruise

*This page written by Claude*

`mbat` simulates the Massachusetts Bay AUV Testbed, centred on the dumping area east of Boston (datum 42.40587 N, 70.5619 W). The ship *Resolution* commands *Macrura*, a Bluefin 21 towing a passive array, over simulated acoustic communications. Macrura dives, loiters and tracks a simulated target. This is milestone M1 of the [plan](../../../../core/src/doc/plan/claude/10-milestone-mbat-macrura.md).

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

To turn macrura's sonar on, send a deploy command from goby_liaison's Commander: `lamss.autonomy.LAMSS_DEPLOY` with `_rcv_id: 4`, `Sonar_Control: SONAR_CONTROL_ON`, `Sonar_Process: SONAR_PROCESS_ON`, and the loiter values above. Within a few minutes the track `macrura_track_0` appears on the map, north-east of macrura.

```sh
lm m status mbat                                  # every process RUNNING
lm m tail mbat -f                                 # follow the logs
lm m stop mbat
```

`lm m sim mbat smoke` runs the same cruise twice as fast.

## Test

```sh
lm m test mbat smoke                              # about 6 minutes
```

| Check | Where |
|---|---|
| every subsystem's Goby apps report healthy, and no process exits during the test | `require_app`; `lamss mission test` |
| macrura dives to 15 m, settles for 30 s, then holds 15 ± 2 m inside its loiter for 40 s | test steps 2–4 |
| macrura's `LAMSS_STATUS` reaches resolution over acomms, as a `NODE_REPORT` and a goby `NodeStatus` | step 5 |
| a `LAMSS_DEPLOY` from resolution sends macrura to 25 m | step 6 |
| with the sonar on, macrura's track reaches resolution | step 7 |
| the track's bearing from macrura is within 20° of the true bearing to the target | `check_track_bearing.py`, after the test |
| macrura reaches at least 3 consecutive waypoints of its loiter clockwise, at 15 ± 2 m throughout | `check_loiter_waypoints.py`, after the test |
| generating the cruise twice gives byte-identical output | `test_mbat_generate.py` |

ctest runs these as `lamss_mit_mission_mbat_smoke`, `lamss_mit_mission_mbat_smoke_bearing`, `lamss_mit_mission_mbat_smoke_waypoints` and `lamss_mit_mission_mbat_generate`; `lamss_mit_mission_mbat_check_loiter_waypoints` tests the waypoint check itself. Configuring with `-DLAMSS_MIT_MBAT_REALTIME_TEST=ON` adds `lamss_mit_mission_mbat`, the same test in real time (about 10 minutes).

## Two vehicles

`lm m sim mbat two_auv` adds *Unicorn*, Macrura's sister Bluefin 21 (modem 3). It launches and loiters 600 m east of Macrura, around (600, 0), and gets the third 12 s acomms slot, so each vehicle's status reaches resolution every 36 s. Address a deploy to it with `_rcv_id: 3`.

```sh
lm m test mbat two_auv --test-file mit/src/test/mission_mbat/two_auv.yml   # about 4 minutes
```

The test ([`two_auv.yml`](../../test/mission_mbat/two_auv.yml), ctest `lamss_mit_mission_mbat_two_auv`) checks that both vehicles dive to 15 m, that unicorn loiters around its own deploy point, that both statuses reach resolution, and that a deploy addressed to unicorn sends it to 25 m while macrura stays at 15 m.

## What runs

| Concept | Class | Notes |
|---|---|---|
| Cruise | [`mbat`](../../../missions/cruise/mbat/mbat.py), variants [`smoke`](../../../missions/cruise/mbat/mbat_smoke.py), [`two_auv`](../../../missions/cruise/mbat/mbat_two_auv.py) | datum, `op_box` (±4 km), `gateway_buoy`, `acomms` (`lamss_status`, `lamss_deploy`, `lamss_track`; a 12 s slot each for resolution and macrura, and for unicorn with `two_auv`), `target` (broadband 500–1500 Hz, 1.8 km north-east); `smoke` sets `warp` to 2 |
| Fleet | [`mit_bf21`](../../../missions/fleet/mit_bf21/mit_bf21.py), variant [`two_auv`](../../../missions/fleet/mit_bf21/mit_bf21_two_auv.py) | `resolution`, `macrura` (topside `resolution`); `two_auv` adds `unicorn` |
| Platform | [`resolution`](../../../missions/platform/topside/resolution/resolution.py) | a [`topside`](../../../../core/src/doc/missions/platforms.md) with [`udp` acomms](../../../../core/src/doc/missions/components.md#acomms), modem 1 |
| Platform | [`mit_bluefin21`](../../../missions/platform/auv/propellor/bluefin21/mit_bluefin21/mit_bluefin21.py) | a [`bluefin21`](../../../../autonomy/src/doc/missions/components.md) with `udp` acomms and the [passive sonar](../../../../sonar/src/doc/missions/components.md); in simulation, a `sensor_sim` subsystem |
| Platform | [`macrura`](../../../missions/platform/auv/propellor/bluefin21/mit_bluefin21/macrura/macrura.py), [`unicorn`](../../../missions/platform/auv/propellor/bluefin21/mit_bluefin21/unicorn/unicorn.py) | `mit_bluefin21`s, modems 4 and 3 |
| Environment | [`mass_bay`](../../../missions/environment/atlantic/mass_bay/mass_bay.py) | Gulf of Maine bathymetry ([data](../../../missions/environment/atlantic/mass_bay/data/README.md)), 1480 m/s at the surface, 100 m for the acoustics |

| Subsystem | Processes besides gobyd, MOOSDB, the gateway, goby_coroner, goby_logger |
|---|---|
| `resolution_main` | pViewMessage, pAcommsHandler; with `gui`, goby_liaison and pMarineViewer |
| `macrura_main` (and `unicorn_main`) | pViewMessage, pNodeReporter, pLamssMissionManager, pBasicContactMgr, pHelmIvP, iFrontSeat_bluefin, pAcommsHandler, pLamssAEL, pLamssCBF, pLamssBearingTracker, pGeoTracker, pLamssTrackManager |
| `macrura_frontseat_sim` (and `unicorn_…`) | uMVS_Bluefin, pMarinePID, iBackSeatServer, pEchoVar, uSimGPS, iNoaaBathy |
| `macrura_sensor_sim` (and `unicorn_…`) | uSimTargets, uSimTowedArray, uSimNoiseCovariance, uSimPassiveSonar, sonar_data_cleaner, pMOOSLink |
