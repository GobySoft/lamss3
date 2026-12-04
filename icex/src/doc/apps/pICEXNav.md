---
title: pICEXNav
toolbox: icex
kind: goby-moos-app
source: icex/src/bin/pICEXNav/
inferred_by: Claude
inferred_from: 2086511
status: inferred
reviewed_by:
reviewed_on:
launched_by: [icex icex_nav component]
---

# pICEXNav

!!! warning "Inferred by Claude"
    Written by Claude, who also wrote the app, from the source at `2086511`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

The vehicle's side of the ICEX tracking range, in the role the 2020 `pHydroMAN_ICEXManager` had for the internal HydroMAN: it turns each `TrackingResult` the topside's `lamss_icex_tracker` sends this vehicle into the camp's position for pLamssMissionManager, which moves the op region and abort point with it, and, with `hydroman`, a position fix for HydroMAN 3 and the ice camp's drift for HydroMAN's DVL processing **[code]**. The first is the role the 2020 pLamssMissionManager's own tracking handler had **[code]**.

## Interfaces

<!-- The tables between the GENERATED markers come from `lamss docs extract <app>`, and
`lamss docs check` (in CI) fails when they drift from the code. Rows are matched by name: the
script keeps "Meaning" and "Notes", and any cell the code does not determine (a refined
"Type / format", for example). Handler is the handling function; Where is the source file. -->

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `ICEX20_TRACKING_VEHICLE_POS_IN` | MOOS | string: Goby MOOS protobuf, `lamss.icex.TrackingResult` | `handle_tracking_result` | The tracking range's correction, posted by pAcommsHandler when it arrives over acomms **[code]** | only those with `dest` equal to `modem_id` |
| `HYDROMAN_NAV_DATA` | MOOS | string: Goby MOOS protobuf, `goby.middleware.frontseat.protobuf.NodeStatus` | `handle_nav` | HydroMAN's solution, from iHydroMAN_LAMSS **[code]** | only with `hydroman`; kept for `nav_buffer_seconds` |
| `ICEX_VEHICLE_TRANSMIT_SELECTION_IN` | MOOS | string: Goby MOOS protobuf, `lamss.icex.VehicleTransmitSelection` | `handle_transmit_selection` | The topside's choice of the modem this vehicle transmits on, posted by pAcommsHandler when it arrives over acomms **[code]** | only with `transmit_swap`, and only those with `dest` equal to `modem_id` |
| `ACOMMS_CONFIG` | MOOS | string: base64 of a serialized `goby.apps.moos.protobuf.pAcommsHandlerConfig` | `handle_acomms_config` | pAcommsHandler's configuration, with its drivers' modem IDs as they are now **[code]** | only with `transmit_swap`; the answer to `ACOMMS_CONFIG_REQUEST` |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `ACOMMS_CONFIG_REQUEST` | MOOS | string: `pICEXNav` | `ICEXNav.cpp` | Asks pAcommsHandler for `ACOMMS_CONFIG` **[code]** | at startup and 5 s after each swap, repeated every 5 s until it answers |
| `ICEX_VEHICLE_TRANSMIT_MODEM` | MOOS | string: `TRANSMIT_10KHZ` or `TRANSMIT_25KHZ` | `ICEXNav.cpp` | The modem pAcommsHandler's primary driver is, from `ACOMMS_CONFIG` **[code]** | warns when it is not the one last selected |
| `ACOMMS_DRIVER_RESET` | MOOS | string: `Reset` | `ICEXNav.cpp` | Makes pAcommsHandler, with `MOVE_LISTEN_DRIVER_TO_PRIMARY`, swap its primary and listen drivers and their modem IDs **[code]** | three per swap (see Behaviour) |
| `ACOMMS_MAC_CYCLE_UPDATE` | MOOS | string: Goby MOOS protobuf, `goby.acomms.protobuf.MACUpdate` | `ICEXNav.cpp` | The MAC cycle for the selected modem, `transmit_swap`'s `cycle_10khz` or `cycle_25khz`, as an `ASSIGN` to `modem_id` **[code]** | with each swap |
| `OPERATION_REFERENCE` | MOOS | string: Goby MOOS protobuf, `lamss.autonomy.OperationReference` | `ICEXNav.cpp` | The camp's (hydrohole's) local x/y at the vehicle's transmit time and its drift velocity; `acomms_contact`, and `vehicle_fix` when the same result corrected the vehicle **[code]** | for pLamssMissionManager's `dynamic_opregion`, which moves the operation with the camp |
| `ICECAMP_DRIFT` | MOOS | string: protobuf text of HydroMAN's `hydroman.internal.STATE` (`time`, `vel_xdot`, `vel_ydot`), no type prefix | `ICEXNav.cpp` | The ice camp's drift velocity (m/s, east and north) **[code]** | for pHM_DVLProcessor in the `nav` subsystem, where pMOOSLink takes it |
| `HYDROMAN_ICEX_TRACK_UPDATE` | MOOS | string: Goby MOOS protobuf, `lamss.hydroman.HydromanInternal` with `track_update` | `ICEXNav.cpp` | The vehicle's position at its transmit time, corrected by the tracking range, with the fix's error **[code]** | iHydroMAN_LAMSS passes it to HydroMAN as a track fix |
<!-- END GENERATED publishes -->

### Configuration

<!-- For Goby-config apps (GobyMOOSApp, Goby3): generated from the config proto (fields, types,
defaults, (goby.field).description) and the `-e` example. For CMOOSApp: generated from the
GetConfigurationParam / m_MissionReader calls. -->

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `common` | GobyMOOSAppConfig |  | no | Configuration common to all Goby MOOS applications |
| `modem_id` | int32 |  | yes | This vehicle's modem ID: TrackingResults for others are ignored |
| `hydroman` | bool | `true` | no | Pass the fixes and the camp's drift to HydroMAN; without, only the camp's position (OPERATION_REFERENCE) is posted |
| `nav_buffer_seconds` | double | `600` | no | How much of HydroMAN's solution to keep, to find where it put the vehicle when it transmitted |
| `transmit_swap` | TransmitSwap |  | no | Swap pAcommsHandler's 10 and 25 kHz modems on a VehicleTransmitSelection; without, those are ignored |
<!-- END GENERATED config -->

Example (from the `icex_nav` component):

```
ProcessConfig = pICEXNav
{
  common { verbosity: WARN }
  modem_id: 4
  hydroman: false
  nav_buffer_seconds: 600
  transmit_swap {
    cycle_10khz {
      src: 4
      dest: 4
      update_type: ASSIGN
      slot { type: DATA src: 1 dest: -1 rate: 0 slot_seconds: 15 }
      slot { type: DATA src: 4 dest: 1 rate: 1 slot_seconds: 15 }
    }
    cycle_25khz {
      src: 4
      dest: 4
      update_type: ASSIGN
      slot { type: DATA src: 1 dest: -1 rate: 0 slot_seconds: 15 }
      slot { type: DATA src: 4 dest: 16 rate: 1 slot_seconds: 15 }
    }
  }
}
```

### Files, devices and external programs

None **[code]**.

## Behaviour

- Camp following: for each `TrackingResult` addressed to `modem_id`, it posts the hydrohole's position, timed at `vehicle_tx_time`, and the camp's drift from `hydrohole_drift` as `OPERATION_REFERENCE`, unless the position is not finite **[code]**. pLamssMissionManager carries the camp forward by that drift, and moves its op region, abort point and deploy patterns with it. The rest needs `hydroman` **[code]**.
- It keeps HydroMAN's solutions (`HYDROMAN_NAV_DATA`) for `nav_buffer_seconds` **[code]**.
- For each `TrackingResult` addressed to `modem_id`, it posts the camp's drift from `hydrohole_drift` (speed towards heading, as east and north velocities) as `ICECAMP_DRIFT`; `TrackingResult` carries the speed to 0.01 m/s (its DCCL precision, enough for the owner) **[code]**.
- The tracker's `vehicle_pos` is a correction to where the vehicle said it was when it transmitted (its `LAMSS_STATUS`, which HydroMAN's solution set). So it adds the correction to the first buffered solution at or after `vehicle_tx_time` and posts the result, with the fix's standard deviations and correlation, as `HYDROMAN_ICEX_TRACK_UPDATE` **[code]**. Without a buffered solution that late, or with a NaN correction (a fix from too few buoys), it posts no track update **[code]**.

*This section written by Claude*

- Transmit swap (with `transmit_swap`): a `VehicleTransmitSelection` addressed to `modem_id` that names the other modem makes it post `ACOMMS_DRIVER_RESET`, so that pAcommsHandler, with a 25 kHz listen driver and `MOVE_LISTEN_DRIVER_TO_PRIMARY`, makes that driver its primary and gives it the vehicle's modem ID, and the matching cycle as `ACOMMS_MAC_CYCLE_UPDATE` **[code]**. A selection of the modem already in use changes nothing **[code]**. The vehicle keeps receiving on the other modem, so the topside can move it back **[test]**.
- It posts three resets for each swap: goby3's pAcommsHandler (3.7) never restarts the old primary driver after a swap, so after a single reset the 10 kHz modem stays shut down and the vehicle no longer hears the topside. An odd number above one swaps once and restarts both, and still does so once pAcommsHandler restarts the old driver itself **[test]**.
- It asks for pAcommsHandler's configuration (`ACOMMS_CONFIG_REQUEST`) at startup and 5 s after each swap, and posts the modem whose driver has the vehicle's modem ID as `ICEX_VEHICLE_TRANSMIT_MODEM` **[code]**. icex's gateway plugin also publishes the configuration on Goby (`lamss::icex::acomms_config_response`), where `lamss_icex_mission_icex20_transmit_25khz` checks the drivers' modem IDs **[test]**.

## Running it

The `icex_nav` component runs it on the vehicle's main subsystem; `icex20` gives it to Macrura, with pLamssMissionManager's `follow_reference`. `lamss_icex_mission_icex20_camp_following` checks that the op region and homing point follow the camp, with the ice drifting at 0.5 m/s **[test]**. With its `hydroman` parameter it runs beside `hydroman_client`: `icex20 hydroman` gives Macrura both, a `nav` subsystem with HydroMAN in ice-tracking mode and a pMOOSLink that brings `ICECAMP_DRIFT` into it. `lamss_icex_mission_icex20_hydroman_nav` checks that HydroMAN takes the fixes (`TRACK_UPDATE`), stays within 10 m of them in the median (`HYDROMAN_VS_TRACKER`) and gets a non-zero camp drift **[test]**.

## Known issues and open questions

- *This item written by Claude.* The three resets per swap work around goby3's `CpAcommsHandler::handle_driver_reset`, which passes `driver_` by reference to `driver_reset`; once it takes the driver by value, one reset would do. With that change to goby3 and one reset, `lamss_icex_mission_icex20_transmit_25khz` passes; with the packaged pAcommsHandler and one reset, Macrura does not swap back.

## History

Written for lamss3 (2026-12) after `pHydroMAN_ICEXManager` (lamss-shared `src/moos/HydroMANToolbox`, Supun Randeni), which did the same for the internal HydroMAN 1.x and posted the drift as `lamss.hydroman.CampDrift`; HydroMAN 3's pHM_DVLProcessor reads `hydroman.internal.STATE` instead.
