---
title: uSimModemRange
toolbox: virtual_ocean
kind: goby-moos-app
source: virtual_ocean/src/bin/uSimModemRange/
inferred_by: Claude
inferred_from: e9add6d
status: inferred
reviewed_by:
reviewed_on:
launched_by: [none yet]
---

# uSimModemRange

!!! warning "Inferred by Claude"
    Written by Claude from the source at `e9add6d`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

Turns the virtual ocean's ray traces into the acoustic group velocity between each vehicle and each modem mooring, so that a tracker can convert modem travel times into ranges **[code]**. ICEX20's `lamss_icex_tracker` read its `TRANSMISSION_GRP_VEL` for the paths from the hydrohole and buoys to the vehicle; `uSimModemNetwork` answers its impulse requests **[guess]**.

## Interfaces

<!-- The tables between the GENERATED markers come from `lamss docs extract <app>`, and
`lamss docs check` (in CI) fails when they drift from the code. Rows are matched by name: the
script keeps "Meaning" and "Notes", and any cell the code does not determine (a refined
"Type / format", for example). Handler is the handling function; Where is the source file. -->

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `IMPULSE_RESPONSE` | MOOS | string: Goby MOOS protobuf, `netsim.protobuf.ImpulseResponse` | `handle_impulse_response` | Ray arrivals between a source and a receiver **[code]** | only pairs it requested are used |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `TRANSMISSION_GRP_VEL` | MOOS | string: Goby MOOS protobuf, `lamss.virtual_ocean.TransmitGroupVelocity` | `SimModemRange.cpp` | Range, delay, group velocity and its standard deviation for one source–receiver pair **[code]** | on Goby as `lamss::moos::TRANSMISSION_GRP_VEL`, through virtual_ocean's gateway plugin |
| `IMPULSE_REQUEST` | MOOS | string: Goby MOOS protobuf, `netsim.protobuf.ImpulseRequest` | `SimModemRange.cpp` | One source–receiver pair per AppTick, in turn **[code]** |  |
<!-- END GENERATED publishes -->

### Configuration

<!-- For Goby-config apps (GobyMOOSApp, Goby3): generated from the config proto (fields, types,
defaults, (goby.field).description) and the `-e` example. For CMOOSApp: generated from the
GetConfigurationParam / m_MissionReader calls. -->

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `common` | GobyMOOSAppConfig |  | no | Configuration common to all Goby MOOS applications |
| `mobile_nodes` | repeated string |  | no | Sources: the vehicles **[code]** |
| `modem_moorings` | repeated string |  | no | Receivers: the buoys and the hydrohole **[code]** |
| `default_group_speed` | double | `1440` | no | Group velocity (m/s) when a response has no rays **[code]** |
| `sound_speed_std` | double | `0.5` | no | Standard deviation (m/s) added in quadrature to the ray-spread one **[code]** |
<!-- END GENERATED config -->

Example (as in ICEX20):

```
ProcessConfig = uSimModemRange
{
  mobile_nodes: "macrura"
  modem_moorings: "hydrohole"
  modem_moorings: "h1"
}
```

### Files, devices and external programs

None **[code]**.

## Behaviour

- Each AppTick it requests the impulse response of the next source–receiver pair, cycling through every vehicle and mooring **[code]**.
- On a response for a pair it requested, it takes the arrivals with the fewest bounces (direct paths first, then one bounce, ...), averages their delays and computes a power-weighted delay spread **[code]**. Group velocity is range / delay; its standard deviation combines the spread with `sound_speed_std` **[code]**.
- The range and arrivals used are those of the **previous** response for that pair, which is stored after the computation, so each velocity lags one response behind and the first is `default_group_speed` with range 0 **[code]**. The ICEX20 topside logs show the same: 16 such first messages, then 8,929 computed ones **[test]**.

## Running it

No mission component launches it yet; the `icex20` cruise will, beside `uSimModemNetwork`. `lamss_virtual_ocean_moos_smoke` checks that it requests impulse responses and publishes a group velocity for a response **[test]**.

## Known issues and open questions

- The one-response lag above: intended, or should a velocity use the response just received?
- The delay spread's normaliser counts every arrival, not only those of the chosen bounce group.

## History

From `lamss-shared/src/moos/uSimModemRange`, first committed 2019-11-21 by Henrik Schmidt (copied from `uSimModemSignal`) for ICEX20; standard deviation and bounce selection added in December 2019, netsim namespace changes by Toby Schneider in 2020. Ported with its history: the config proto is in `lamss.virtual_ocean`, the unused CMOOSApp `main` and newmat include are gone, and it no longer indexes an empty list of pairs when none are configured.
