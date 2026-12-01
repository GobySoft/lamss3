# MBAT cruise

*This page written by Claude*

`mbat` simulates the Massachusetts Bay AUV Testbed, centred on the dumping area east of Boston (datum 42.40587 N, 70.5619 W). It is milestone M1 of the [plan](../../../../core/src/doc/plan/claude/10-milestone-mbat-macrura.md), which builds it up in steps. So far it runs the topside and macrura, which loiters at its deploy point, talks to the topside over simulated acomms (UDP), and tracks a simulated target with its towed array.

| Concept | Class | Notes |
|---|---|---|
| Cruise | [`mbat`](../../../missions/cruise/mbat/mbat.py) | datum, `op_box` (±4 km), `gateway_buoy`, `acomms` (`lamss_status`, `lamss_deploy`, `lamss_track`; 12 s slots for resolution and macrura), `target` (broadband 500–1500 Hz, 1.8 km north-east) |
| Fleet | [`mit_bf21`](../../../missions/fleet/mit_bf21/mit_bf21.py) | `resolution`, `macrura` (topside `resolution`) |
| Platform | [`resolution`](../../../missions/platform/topside/resolution/resolution.py) | a [`topside`](../../../../core/src/doc/missions/platforms.md) with [`udp` acomms](../../../../core/src/doc/missions/components.md#acomms), modem 1 |
| Platform | [`macrura`](../../../missions/platform/auv/propellor/bluefin21/macrura/macrura.py) | a [`bluefin21`](../../../../autonomy/src/doc/missions/components.md) with `udp` acomms and the [passive sonar](../../../../sonar/src/doc/missions/components.md), modem 4 |
| Component | [`auv_behaviors`](#auv_behaviors) | macrura's pHelmIvP behaviours |
| Environment | [`mass_bay`](../../../missions/environment/atlantic/mass_bay/mass_bay.py) | Gulf of Maine bathymetry ([data](../../../missions/environment/atlantic/mass_bay/data/README.md)), 1480 m/s at the surface |

```sh
lamss toolbox activate mit gui   # gui is optional: it adds goby_liaison and pMarineViewer
lamss build
lm m sim mbat
lm m test mbat                   # healthy; macrura reaches 15 m; acomms both ways; a track (about 10 min)
lm m stop mbat
```

The ctest `lamss_mit_mission_mbat` runs the same test.

| Subsystem | Processes besides gobyd, MOOSDB, the gateway, goby_coroner, goby_logger |
|---|---|
| `resolution_main` | pViewMessage, pAcommsHandler; with `gui`, goby_liaison and pMarineViewer |
| `macrura_main` | pViewMessage, pNodeReporter, pLamssMissionManager, pBasicContactMgr, pHelmIvP, iFrontSeat_bluefin, pAcommsHandler, pLamssAEL, pLamssCBF, pLamssBearingTracker, pGeoTracker, pLamssTrackManager; with `gui`, goby_liaison |
| `macrura_frontseat_sim` | uMVS_Bluefin, pMarinePID, iBackSeatServer, pEchoVar, uSimGPS, iNoaaBathy |
| `macrura_sensor_sim` | uSimTargets, uSimTowedArray, uSimNoiseCovariance, uSimPassiveSonar, sonar_data_cleaner, pMOOSLink |

Thirty seconds after its first GPS fix, macrura's mission manager carries out the initial deploy: a loiter of radius 200 m around (0, 0) at 15 m depth and 1.8 m/s.

Every 24 s cycle, macrura's `LAMSS_STATUS` reaches resolution, where it becomes a `NODE_REPORT`. The gateway plugin publishes that to Goby, so macrura appears on resolution's goby_liaison map. Resolution can command macrura from goby_liaison's commander, or from anything that publishes a `lamss.autonomy.LAMSS_DEPLOY` with `_rcv_id: 4` on `lamss::goby::pAcommsHandler_multiplex`. The test does this to send macrura to 25 m.

The sonar starts off, as on the real vehicle. A deploy with `Sonar_Control: SONAR_CONTROL_ON` and `Sonar_Process: SONAR_PROCESS_ON` turns it on; the test sends one from resolution. Within a few minutes macrura tracks the target, posts it as `priority_trk`, and sends a `LAMSS_TRACK` that shows on resolution's map as `macrura_track_<n>`.

## Acomms messages

MIT's messages for the [`acomms`](../../../../core/src/doc/missions/components.md#acomms) component, which a cruise names in `acomms.messages`, are in [`missions/component/acomms/messages/`](../../../missions/component/acomms/messages):

- [`lamss_status`](../../../missions/component/acomms/messages/lamss_status.pb.cfg.j2) is the `missions-lamss` `LAMSS_STATUS` entry, sent every 5 s on demand. Where it is received it posts `LAMSS_STATUS_IN`, `NODE_REPORT`, `<NAME>_NAV_*` and the rest the old topside read. The publishes of the thermocline fields that `lamss.core.LAMSS_STATUS` no longer has are dropped.
- [`lamss_deploy`](../../../missions/component/acomms/messages/lamss_deploy.pb.cfg.j2) carries `lamss.autonomy.LAMSS_DEPLOY` from `LAMSS_DEPLOY_OUT` to the receiver's `LAMSS_DEPLOY_IN`, which `pLamssMissionManager` acts on. A topside queues it to send (`NO_MANIP`); a vehicle only loops its own back (`LOOPBACK`, `NO_QUEUE`), as in `missions-lamss`. `pLamssMissionManager` also sets the startup variables `pInitializer` used to set: `LAT_ORIGIN`, `LONG_ORIGIN`, `OP_BOX` and `SONAR_CONTROL`/`SONAR_PROCESS` `OFF`.
- [`lamss_track`](../../../missions/component/acomms/messages/lamss_track.pb.cfg.j2) carries pLamssTrackManager's `TRACK_REPORT`. Where it is received it posts `LAMSS_TRACK_IN` and `NODE_REPORT`s of the vehicle and of the track (`<vehicle>_track_<n>`, type `track`), so the topside's goby_liaison map shows the track. The vehicle's own `pLamssTrackManager` posts the track as `priority_trk`.

## auv_behaviors

[`auv_behaviors.py`](../../../missions/component/auv_behaviors/auv_behaviors.py): MIT's AUV behaviours for the [`ivp`](../../../../autonomy/src/doc/missions/components.md#ivp) component's pHelmIvP, as `.bhv` plugs. They are the macrura behavior set of `missions-lamss` (mode tree driven by `pLamssMissionManager`), one plug per `missions-lamss` `auv_plugs` file they come from: `bhv_initialize`, `bhv_modes`, `bhv_surface`, the `bhv_deploy_*` and `bhv_prosecute_*` modes, `bhv_drifting`, `bhv_abort`, `bhv_descent`, `bhv_misc`, and the safety plugs `bhv_ops_safety`, `bhv_avoid_obstacles` (from the `missions-lamss` mbat cruise), `bhv_avoid_collision` and `bhv_auv_safety`; the array's `bhv_array_safety` is the `sonar` toolbox's [`passive`](../../../../sonar/src/doc/missions/components.md) component's. The changes from `missions-lamss`:

- The vehicle, topside, `operation_radius`, the cruise's `op_box` and its `gateway_buoy` are filled in.
- Parameters renamed in MOOS-IvP 24.8: `active_grade` is `pwt_grade`, `BHV_Trail`'s `max_range` is `pwt_outer_dist`, and `all_clear_distance` is gone.
- `BHV_AvoidObstacle` is `component.ivp.avoid_obstacle`, `BHV_AvoidObstacleV24` with MOOS-IvP 24.8 or later (its `buffer_dist` is dropped).
- `BHV_ZigZag` is `BHV_LamssZigZag`.

`bhv_ops_safety` reads `cruise.op_box` (a list of `[x, y]` vertices) and `bhv_avoid_obstacles` reads `cruise.gateway_buoy` (`x`, `y`), so a cruise using `auv_behaviors` must set both.
