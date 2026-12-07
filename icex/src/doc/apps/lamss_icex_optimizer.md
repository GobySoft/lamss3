---
title: lamss_icex_optimizer
toolbox: icex
kind: goby-app
source: icex/src/bin/lamss_icex_optimizer/
inferred_by: Claude
inferred_from: 54910e7
status: inferred
reviewed_by:
reviewed_on:
launched_by: [none yet]
---

# lamss_icex_optimizer

!!! warning "Inferred by Claude"
    Written by Claude from the source at `54910e7`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

Chooses which ice buoy transmits to the vehicle and which receive layer (shallow or deep) the buoys listen on, from the virtual ocean's predicted performance at the vehicle's current position **[code]**. In automatic mode its choice goes to `lamss_icex_tracker`; in manual mode it still reports what it would choose **[code]**.

## Interfaces

<!-- The tables between the GENERATED markers come from `lamss docs extract <app>`, and
`lamss docs check` (in CI) fails when they drift from the code. Rows are matched by name: the
script keeps "Meaning" and "Notes", and any cell the code does not determine (a refined
"Type / format", for example). Handler is the handling function; Where is the source file. -->

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `lamss::icex::groups::icex_selection_request` | Goby interprocess | lamss::icex::TransmitSelection | `icex_optimizer.cpp` | Manual or automatic selection mode, from the operator **[code]** | in automatic mode it publishes its own choices on the same group |
| `lamss::core::groups::lamss_status_in` | Goby interprocess | lamss::core::LAMSS_STATUS | `icex_optimizer.cpp` | The optimized vehicle's status (`optimize_for_modem_id`) **[code]** | starts a performance request, `request_delay` later |
| `lamss::virtual_ocean::groups::objfunc_response` | Goby interprocess | netsim::protobuf::ObjFuncResponse | `icex_optimizer.cpp` | The virtual ocean's predicted SNR, MPP and metric per buoy and depth **[code]** | from uSimModemNetwork, through virtual_ocean's gateway plugin |
| `lamss::icex::groups::icex_tracker_mm_rx` | Goby interprocess | lamss::core::NamedModemTransmission | `icex_optimizer.cpp` | What each buoy's modem actually received **[code]** | kept for the optimizer report |
| `lamss::core::groups::node_report` | Goby interprocess | lamss::core::LegacyNodeReport | `icex_optimizer.cpp` | Buoy positions `h1`... **[code]** | for each buoy's range to the vehicle |
| `lamss::core::groups::acomms_mac_slot_start` | Goby interprocess | ModemTransmission | `icex_optimizer.cpp` | Start of the optimized vehicle's slot **[code]** | publishes and resets the optimizer report |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `lamss::icex::groups::optimizer_data` | Goby interprocess |  | `icex_optimizer.cpp` | `ICEXOptimizerData`: the request, the prediction, the actual and automatic selections and the receptions, once per vehicle slot **[code]** |  |
| `lamss::virtual_ocean::groups::objfunc_request` | Goby interprocess |  | `icex_optimizer.cpp` | `ObjFuncRequest`: the vehicle and, per buoy, its range and the shallow, deep and transmit depths **[code]** | answered by uSimModemNetwork |
| `lamss::icex::groups::icex_selection_request` | Goby interprocess |  | `icex_optimizer.cpp` | Manual or automatic selection mode, from the operator **[code]** | in automatic mode it publishes its own choices on the same group |
<!-- END GENERATED publishes -->

### Configuration

<!-- For Goby-config apps (GobyMOOSApp, Goby3): generated from the config proto (fields, types,
defaults, (goby.field).description) and the `-e` example. For CMOOSApp: generated from the
GetConfigurationParam / m_MissionReader calls. -->

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `app` | AppConfig |  | no |  |
| `interprocess` | InterProcessPortalConfig |  | no |  |
| `initial_selection` | TransmitSelection |  | yes |  |
| `optimize_for_modem_id` | int32 |  | yes |  |
| `optimize_for_name` | string |  | yes |  |
| `beacon_depth` | repeated BeaconDepth |  | no |  |
| `request_delay` | double | `5` | no |  |
| `request_timeout` | double | `5` | no |  |
| `publish_selection` | bool | `true` | no |  |
<!-- END GENERATED config -->

Example (from `<app>.moos` / `<app> -e`):

```
ProcessConfig = <app>
{
}
```

### Files, devices and external programs

None **[code]**.

## Behaviour

- Each status from the optimized vehicle starts a performance request to the virtual ocean `request_delay` later; a request unanswered after `request_timeout` is dropped **[code]**.
- From the response it ranks the buoys for each metric (SNR, MPP, and the predicted metric in dB, MAE) and picks the receive layer whose best buoys perform better, and the best transmitter **[code]**.
- The vehicle's range to each buoy uses its reported latitude and longitude, converted with the app's geodesy **[code]**.

## Running it

The `icex_optimizer` component, on the camp in the `icex20` cruise, with uSimModemNetwork in `net_sim` answering its requests. `lamss_icex_mission_icex20_acceptance` switches it to automatic mode and expects it to move the transmitter as the vehicle goes round its loiter **[test]**.

## Running on a recording

*This section written by Claude*

On a recording (`lm m replay ... --rerun optimizer`) the recorded `ObjFuncResponse`s answer it (their `requestor` is `icex_optimizer`), as no virtual ocean runs; its own requests go unanswered. The recorded selection requests are the ones the tracker followed, so with `publish_selection: false` its automatic choices are only reported in `optimizer_data` **[code]**.

## Known issues and open questions

- The MAE metric is not described in the ICEX papers.

## History

From `lamss-shared/src/goby/icex_optimizer`, first committed 2020-02-14 by Toby Schneider. Out of the LAMSS build since December 2023. Ported with its history: config and messages in `lamss.icex`, groups from core, virtual_ocean and icex, and the vehicle's position from latitude and longitude.
