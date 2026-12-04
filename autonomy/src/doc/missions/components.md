# Mission components and platforms

*This page written by Claude*

`autonomy` adds the vehicle's decision making and its link to the vehicle computer to the [core components](../../../../core/src/doc/missions/components.md), and the propeller-driven AUV platforms built from them. The classes live in [`autonomy/missions/`](../../../missions).

## Platforms

| Platform | Subclass of | Adds |
|---|---|---|
| [`propellor`](../../../missions/platform/auv/propellor/propellor.py) | `auv` | `mission_manager`, `ivp` |
| [`hybrid`](../../../missions/platform/auv/hybrid/hybrid.py) | `auv` | `mission_manager`, `ivp` with a `glideslope` domain |

The `mit` toolbox's [`bluefin21`](../../../../mit/src/doc/missions/mbat.md), and so macrura and unicorn, is a `propellor` with the `frontseat` and `frontseat_sim` components below.

```mermaid
flowchart LR
  subgraph main [macrura: main]
    helm[pHelmIvP] -- DESIRED_* --> ifs[iFrontSeat_bluefin]
    mm[pLamssMissionManager] -- MODE vars --> helm
    ifs -- NAV_*, IFS_DATA_IN --> mm
    ifs -- NAV_* --> helm
  end
  subgraph fss [macrura: frontseat_sim]
    bss[iBackSeatServer] --> pid[pMarinePID] --> mvs[uMVS_Bluefin]
    mvs -- FRONTSEAT_* --> bss
  end
  ifs <-- Huxley over TCP, port backseat --> bss
```

## Components

| Component | Processes | Notes |
|---|---|---|
| [`mission_manager`](#mission_manager) | `pLamssMissionManager` | needs the platform's `topside` |
| [`ivp`](#ivp) | `pBasicContactMgr`, `pHelmIvP` | reads the behaviour plugs of other components; requires `mission_manager` |
| [`frontseat`](#frontseat) (Bluefin) | `iFrontSeat_bluefin` | Goby3's driver, from the `goby3-moos` package |
| [`frontseat_sim`](#frontseat_sim) (Bluefin) | `uMVS_Bluefin`, `pMarinePID`, `iBackSeatServer` | simulation only; port `backseat` |
| [`frontseat`](#frontseat-hybrid-uuv) (LAMSS hybrid) | `iLamssFrontSeat` | |
| [`frontseat_sim`](#frontseat_sim-hybrid-uuv) (LAMSS hybrid) | `uSimUnderseaVehicle_Vlamss`, `pControlEngine_Vlamss`, `pActuatorMap_HybridUUV`, `pFrontSeatData`, `pEchoVar` | simulation only; the vehicle from the platform's `hybrid` param |

### mission_manager

[`mission_manager.py`](../../../missions/component/mission_manager/mission_manager.py): the [pLamssMissionManager](../apps/pLamssMissionManager.md) state machine. Thirty seconds after its first GPS fix it carries out `initial_transit` and then `initial_deploy`, as if the topside had sent them.

| Parameter | Default | Meaning |
|---|---|---|
| `initial_deploy` | loiter at (0, 0), 200 m radius, 6 segments, 15 m at 1.8 m/s | `mode`, `depth_mode`, `x`, `y`, `speed`, `upper_depth`, `lower_depth`, `altitude`, `loiter_radius`, `loiter_segments`, `survey_*`, `clockwise`, as in `lamss.autonomy.LAMSS_DEPLOY` |
| `initial_transit` | `DIRECT` at 10 m, 1.6 m/s | `mode`, `depth`, `speed` |
| `operation_radius` | 5000 | m |
| `min_opbox_distance` | 100 | m |
| `deploy_duration`, `prosecute_duration` | 4800, 3600 | s |
| `abort` | 50 m east, 50 m north, 5 m deep | `x_offset`, `y_offset`, `depth` |

`topside` (derived) is the platform's `topside`. Its `modem_id` becomes `topside_id`.

### ivp

[`ivp.py`](../../../missions/component/ivp/ivp.py): `pHelmIvP` loading the [LAMSS behaviors](../../lib/behaviors/README.md) from `<prefix>/lib/lamss/ivp_behaviors`, and `pBasicContactMgr`. The behaviours come from other components as `.bhv` [plugs](../../../../docs/missions/templates.md#plugs), assembled into the subsystem's `<platform>__<subsystem>.bhv`, which pHelmIvP reads; the `mit` toolbox's [`auv_behaviors`](../../../../mit/src/doc/missions/mbat.md#auv_behaviors) is MIT's set. A platform with `ivp` needs at least one such component.

`BHV_AvoidObstacle` is `BHV_AvoidObstacleV24` with MOOS-IvP 24.8 or later, which no longer has the old behavior. The parameter `moos_ivp_version` decides, and `ivp` gives the name to behaviour plugs as `component.ivp.avoid_obstacle`; `auto`, the default, reads `pHelmIvP --version` when the mission is generated (Ubuntu 22.04's packages have 19.8.1, 24.04's have 24.8).

### frontseat

[`frontseat/bluefin/bluefin.py`](../../../missions/component/frontseat/bluefin/bluefin.py): `iFrontSeat_bluefin` connects to the Huxley server at `huxley_address`:`huxley_port`. When `huxley_port` is unset, it uses the `backseat` port of the platform's `frontseat_sim` subsystem.

*This paragraph written by Claude.* At run time `huxley_address`, the vehicle computer's address, has no default: it is site-specific and stays out of the repository, so give it with `--set` (generating that platform without it is an error that says so). `huxley_port` defaults to 29500 and `accepting_commands_hook` to `BFCTL_TRIGGER` (`BFMSC_TRIGGER` in simulation). It turns the helm's `DESIRED_*` into commands and publishes `NAV_*` (`legacy_cfg.publish_nav`) and `IFS_DATA_IN` for the mission manager.

### frontseat_sim

[`frontseat_sim/bluefin_sim/bluefin_sim.py`](../../../missions/component/frontseat_sim/bluefin_sim/bluefin_sim.py): stands in for the Bluefin's own computer.
- [uMVS_Bluefin](../apps/uMVS_Bluefin.md) simulates the vehicle dynamics, starting at `launch` (`x`, `y`, `depth`, `heading`).
- `pMarinePID` is the vehicle's autopilot.
- [iBackSeatServer](../apps/iBackSeatServer.md) serves the Huxley protocol on the subsystem's `backseat` port. With `ice.track` (off), its altitude is the range up to ice of `ice.thickness` (2 m) with a roughness of `ice.roughness_mean` (1 m) and `ice.roughness_stdev` (0.25 m), its `dvl_ice_track` mode.

### frontseat (hybrid UUV)

*This section written by Claude*

[`frontseat/lamss_frontseat/lamss_frontseat.py`](../../../missions/component/frontseat/lamss_frontseat/lamss_frontseat.py): [iLamssFrontSeat](../apps/iLamssFrontSeat.md) turns the `FRONTSEAT_*` state that reaches main (over pMOOSLink in simulation) into `IFS_DATA_IN`, named for the platform, from which pLamssMissionManager publishes `NAV_*` and `NAV_DATA`. Unlike `iFrontSeat_bluefin` it sends no commands: the helm's `DESIRED_*`, `GLIDER_MODE` and `DESIRED_BUOYANCY` go straight to the autopilot in `frontseat_sim`.

### frontseat_sim (hybrid UUV)

*This section written by Claude*

[`frontseat_sim/hybrid_sim/hybrid_sim.py`](../../../missions/component/frontseat_sim/hybrid_sim/hybrid_sim.py): a hybrid UUV that drives with its propellers or glides on its buoyancy.
- [pControlEngine_Vlamss](../apps/pControlEngine_Vlamss.md) turns `DESIRED_*` into a `CONTROL_COMMAND`, with per-mode PID gains.
- [pActuatorMap_HybridUUV](../apps/pActuatorMap_HybridUUV.md) maps it onto the vehicle's actuators (`ACTUATOR_DATA`), in propelled or gliding mode by `GLIDER_MODE`.
- [uSimUnderseaVehicle_Vlamss](../apps/uSimUnderseaVehicle_Vlamss.md) integrates the hull and actuators and publishes `FRONTSEAT_*`.
- [pFrontSeatData](../apps/pFrontSeatData.md) and `pEchoVar` give the autopilot `NAV_*`; pFrontSeatData also simulates the DVL's range (`dvl_range`, 0.5–200 m).

The vehicle is the platform's `hybrid` param: `sim`, `actuator_map` and `control`, each the body of that app's ProcessConfig. The `mit` toolbox's Spermwhale and Morpheus read theirs from files beside them.

`ivp`'s `glideslope` param (`[min, max, points]`) adds the `glideslope` domain that BHV_GlideSlopeSpeed needs; the `hybrid` platform sets it to `[-20, 20, 401]`.

## Acomms messages

*This section written by Claude*

`pLamssMissionManager` acts on `lamss.autonomy.LAMSS_DEPLOY`, which the `mit` toolbox's [`lamss_deploy`](../../../../mit/src/doc/missions/mbat.md#acomms-messages) acomms message carries.
