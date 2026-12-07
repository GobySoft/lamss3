---
title: liaison
toolbox: icex
kind: library
source: icex/src/lib/liaison/
inferred_by: Claude
inferred_from: cadb7b4
status: inferred
reviewed_by:
reviewed_on:
launched_by: [viewer (gui), with liaison_plugins as Sea Dragon sets it]
---

# liaison

!!! warning "Inferred by Claude"
    Written by Claude from the source at `cadb7b4`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

`liblamss_icex_liaison.so` is a plugin for Goby3's `goby_liaison` that adds an **ICEXAcomms** tab
**[code]**. The tab shows the topside's acomms as the ICEX20 camp ran them: pAcommsHandler's DCCL
messages, queues, MAC cycle and driver traffic, and the transmissions and receptions of each of
`lamss_icex_tracker`'s modems (the hydrohole and four buoys) with the current transmit and receive
selection **[code]**. It lets the camp's operators see at a glance which modems are working and where
the acomms cycle is **[guess]**. pAcommsHandler's side reaches it through icex's gateway plugin,
which republishes its MOOS variables on the `lamss::icex::groups` the tab reads **[code]**. It is
built only when the `gui` toolbox is active, since it needs Wt **[code]**.

![The ICEXAcomms tab in an icex20 simulation](liaison-icex-tab.png)

*The tab in `lm m sim icex20`, about a minute in: Sea Dragon (modem 1) has transmitted to Macrura (4) through buoy 1,
which the hydrohole and the other buoys heard **[test]**.*

## Interfaces

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `groups::acomms_config_response` | Goby interprocess | goby::apps::moos::protobuf::pAcommsHandlerConfig | `liaison_icex.h` | pAcommsHandler's configuration **[code]** | group `lamss::icex::acomms_config_response`, from MOOS `ACOMMS_CONFIG`; only the first answer is used **[code]** |
| `groups::acomms_queue_size` | Goby interprocess | goby::acomms::protobuf::QueueSize | `liaison_icex.h` | a queue's size **[code]** | from MOOS `ACOMMS_QSIZE` **[code]** |
| `lamss::core::groups::acomms_mac_slot_start` | Goby interprocess | goby::acomms::protobuf::ModemTransmission | `liaison_icex.h` | the start of a MAC slot **[code]** | from core's gateway plugin **[code]** |
| `groups::acomms_modem_transmit` | Goby interprocess | goby::acomms::protobuf::ModemTransmission | `liaison_icex.h` | pAcommsHandler's driver transmitted **[code]** | from MOOS `ACOMMS_MODEM_TRANSMIT` **[code]** |
| `groups::acomms_modem_receive` | Goby interprocess | goby::acomms::protobuf::ModemTransmission | `liaison_icex.h` | pAcommsHandler's driver received **[code]** | from MOOS `ACOMMS_MODEM_RECEIVE` **[code]** |
| `groups::icex_tracker_mm_rx` | Goby interprocess | lamss::core::NamedModemTransmission | `liaison_icex.h` | a tracker modem received **[code]** | from lamss_icex_tracker; `index` picks the modem, out-of-range indices are ignored **[code]** |
| `groups::icex_tracker_mm_tx` | Goby interprocess | lamss::core::NamedModemTransmission | `liaison_icex.h` | a tracker modem transmitted **[code]** | from lamss_icex_tracker **[code]** |
| `groups::icex_transmit_change_notification` | Goby interprocess | lamss::icex::TransmitChangeNotification | `liaison_icex.h` | the tracker's transmit and receive selection **[code]** | shown in Tx/Rx Selection **[code]** |
<!-- END GENERATED subscribes -->

Not found by the extractor:

| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `groups::acomms_queue_receive` | Goby interprocess | any protobuf (`subscribe_type_regex`) | `liaison_icex.h` | a message pAcommsHandler's queue received **[code]** | group `lamss::icex::acomms_queue_receive`, from MOOS `ACOMMS_QUEUE_RECEIVE` **[code]**; sets the queue's "Time since Receive" if its DCCL ID is in the queue configuration **[code]** |

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `groups::acomms_config_request` | Goby interprocess | string | `liaison_icex.cpp` | asks for pAcommsHandler's configuration **[code]** | once per browser session; the gateway plugin posts it as `ACOMMS_CONFIG_REQUEST` **[code]** |
| `groups::acomms_queue_flush` | Goby interprocess | goby::acomms::protobuf::QueueFlush | `liaison_icex.cpp` | empties one queue (*Clear*) **[code]** | the gateway plugin posts it as `ACOMMS_FLUSH_QUEUE` **[code]** |
<!-- END GENERATED publishes -->

### Configuration

<!-- BEGIN GENERATED config -->
| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
<!-- END GENERATED config -->

The tab's settings are an extension of goby_liaison's configuration, `[lamss.icex.acomms_config]`
(`lamss.icex.ICEXAcommsConfig`, field 1013 of `LiaisonConfig`) **[code]**; none of the missions sets
it **[code]**:

| Parameter | Type | Default | Required | Meaning |
|---|---|---|---|---|
| `minimize_dccl` | bool | `false` | no | start with the DCCL panel collapsed **[code]** |
| `minimize_queue` | bool | `false` | no | start with the Queue panel collapsed **[code]** |
| `minimize_amac` | bool | `false` | no | start with the AMAC panel collapsed **[code]** |
| `minimize_driver` | bool | `false` | no | start with the Driver panel collapsed **[code]** |
| `minimize_tracker` | bool | `false` | no | start with the lamss_icex_tracker panel collapsed **[code]** |
| `tracker_num_modems` | int32 | `5` | no | modems shown in the tracker panel: index 0 is the hydrohole, 1 to n − 1 the buoys **[code]** |

It also reads `update_freq` (the tab's refresh rate) and `load_shared_library` (each loaded into
its DCCL codec for custom codecs) from goby_liaison's own configuration **[code]**.

```
[lamss.icex.acomms_config] {
  minimize_dccl: true
  tracker_num_modems: 5
}
```

### Files, devices and external programs

None **[code]**.

## Behaviour

- On opening, each browser session asks for pAcommsHandler's configuration
  (`acomms_config_request`, which the gateway plugin posts as `ACOMMS_CONFIG_REQUEST`) and builds the
  DCCL, Queue and AMAC panels from the first answer **[code]**. In a replay there is no
  pAcommsHandler: the gateway plugin answers with the last configuration it saw played back **[code]**,
  and in a live mission it asks pAcommsHandler once it is up, so that every recording holds one
  **[code]** **[test]**. *Clear* reaches no queue in a replay **[code]**.
- **DCCL**: a list of the queue's DCCL messages; *Show .proto* and *Analyze* show the message's
  definition and DCCL's field-by-field size **[code]** **[test]**.
- **Queue**: per message, its queue size against `max_queue`, the time since the last one was
  received (click it for that message), *Queue Info* (its queue configuration, in a dialog) and
  *Clear*, which publishes a `QueueFlush` for the gateway plugin to post as `ACOMMS_FLUSH_QUEUE`
  **[code]**. *Queue Info* tested in a simulation **[test]**; *Clear* untested.
- **AMAC**: the MAC cycle's slots, the current one in orange, with progress bars for the slot and
  the cycle, driven by `ACOMMS_MAC_SLOT_START` **[code]** **[test]**. Clicking a slot shows its
  configuration **[code]**.
- **Driver**: the last transmission and reception of pAcommsHandler's driver: time since, source,
  destination and bytes, blue when every Micro-Modem status in it is good, orange otherwise, plain
  after 10 s; acknowledgements are skipped **[code]**. Clicking shows the whole `ModemTransmission`
  **[code]**. With a WHOI Micro-Modem or UDP driver (the camp's, to which lamss_icex_tracker relays
  its buoys' Micro-Modem receptions) it also draws a receive-statistics chart: each PSK or FDP
  `receive_stat` in a reception's `micromodem.protobuf.transmission` extension (the modem's
  `$CACST`) adds a point of MSE, SNR in, SNR out, Doppler and percentage of bad frames at its time,
  against seconds ago **[code]**. Each browser session keeps its own points, those older than the
  X range (and beyond 1,000) are dropped, and a note says when there are none **[code]**. The
  `icex20` simulation has none: netsim_udp writes only the one-way travel time into receptions
  **[test]**; points from test receptions posted on `ACOMMS_MODEM_RECEIVE` were drawn **[test]**.
- **lamss_icex_tracker**: the same for each of the tracker's modems, from `icex_tracker_mm_tx` and
  `icex_tracker_mm_rx`, by the message's `index` **[code]** **[test]**; and the last
  `TransmitChangeNotification` (mode, transmit buoy, receive layer, metric), "Current selection
  not known" until the tracker sends one **[code]** **[test]**.
- The panels refresh at `update_freq` while the tab is shown **[code]**.

## Running it

Sea Dragon, the `icex20` topside, lists the gui toolbox's [viewer](../../../../gui/src/doc/missions/viewer.md)
with `liaison_plugins: [liblamss_icex_liaison.so]`, which sets `GOBY_LIAISON_PLUGINS` for its
goby_liaison **[code]**:

```sh
lm tb activate gui icex
lm b
lm m sim icex20       # then open the sea_dragon map address and choose ICEXAcomms
```

By hand: `GOBY_LIAISON_PLUGINS=liblamss_icex_liaison.so goby_liaison goby_liaison.pb.cfg`, with the
library on `LD_LIBRARY_PATH` **[code]**.

`lamss_icex_liaison_load` opens the plugin and checks its entry point and configuration extension,
and `lamss_icex_liaison_example_config` checks that goby_liaison lists the extension with it loaded
**[test]**.

## Known issues and open questions

- Each new browser session asks pAcommsHandler for its configuration again, and goby_liaison's Scope
  tab logs a warning each time that it is larger than its `max_message_size_bytes` **[test]**.

## History

From `lamss-shared` `src/lib/lib_liaison-icex/` (seven commits by Toby Schneider and MIT LAMSS,
2020-03-03 to 2020-03-08), written for ICEX20 against Goby3 and Wt 3 **[code]**. In the port:

- Wt 4: widgets owned by their parents, enum classes, lambdas for `boost::bind`, `std::chrono`
  timers; `goby3_liaison_load` returns `unique_ptr`s, as goby_liaison now expects.
- lamss3's groups and messages: `lamss::icex::groups`, `lamss::core::groups::acomms_mac_slot_start`,
  `lamss.core.NamedModemTransmission`, `lamss.icex.TransmitChangeNotification`.
- The configuration proto is in package `lamss.icex` (was `lamss.icex.protobuf`), in
  `liaison_icex_config.proto`.
- The `goby_liaison_icex` wrapper script, which set `GOBY_LIAISON_PLUGINS`, is replaced by the
  viewer's `liaison_plugins`.

The last 2020 commit ("Disable performance graph", `95e7d66`) commented out the chart's rows, without
a reason **[code]**. As they were, they appended to a model that exists only with a Micro-Modem
driver, so a reception with statistics on the camp's UDP driver dereferenced an unset pointer, and
the rows were never removed **[code]**; that this is why it was disabled is a **[guess]**. They are
restored with the model checked, bounded and drawn for FDP as well as PSK receptions.
