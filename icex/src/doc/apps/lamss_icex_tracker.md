---
title: lamss_icex_tracker
toolbox: icex
kind: goby-app
source: icex/src/bin/lamss_icex_tracker/
inferred_by: Claude
inferred_from: 54910e7
status: inferred
reviewed_by:
reviewed_on:
launched_by: [none yet]
---

# lamss_icex_tracker

!!! warning "Inferred by Claude"
    Written by Claude from the source at `54910e7`, not from a design document or by the app's
    authors.
    Each statement below is tagged: **[code]** read from the code, **[test]** observed in a test or
    a run, **[guess]** inferred intent that nobody has confirmed. Corrections are welcome; a
    maintainer sets `status: reviewed` once the page has been checked.

## Purpose

The ICEX20 tracking range's topside: it relays the camp's acoustic traffic through four ice-buoy modems and a hydrohole modem, times each vehicle transmission's arrival at them, trilaterates the vehicle, and sends the correction back to it as a `TrackingResult` for its HydroMAN navigation **[code]**. In the 2020 field runs the modems were Micro-Modems on Freewave radio links; in simulation they are UDP drivers to `netsim_udp` **[code]** (configuration).

## Interfaces

<!-- The tables between the GENERATED markers come from `lamss docs extract <app>`, and
`lamss docs check` (in CI) fails when they drift from the code. Rows are matched by name: the
script keeps "Meaning" and "Notes", and any cell the code does not determine (a refined
"Type / format", for example). Handler is the handling function; Where is the source file. -->

### Subscribes

<!-- BEGIN GENERATED subscribes -->
| Name | Transport | Type / format | Handler | Meaning | Notes |
|---|---|---|---|---|---|
| `lamss::icex::groups::icex_tracker_mm_rx` | Goby interthread, Goby interprocess | lamss::core::NamedModemTransmission | `icex_tracker.cpp` | Receptions on each buoy or hydrohole modem, tagged with its driver index **[code]** | relayed to pAcommsHandler over UDP; PPS-synchronous one-way travel times are recorded |
| `lamss::icex::groups::icex_tracker_udp_rx` | Goby interthread | goby::middleware::protobuf::IOData | `icex_tracker.cpp` | pAcommsHandler's transmissions, from its UDP driver **[code]** | sent out on the selected transmit buoy's modem |
| `lamss::core::groups::acomms_mac_slot_start` | Goby interprocess | ModemTransmission | `icex_tracker.cpp` | Start of a vehicle's TDMA slot **[code]** | clears that vehicle's travel times and drawings; its transmission is taken to be 1 s later, on the next PPS |
| `lamss::core::groups::lamss_status_in` | Goby interprocess | lamss::core::LAMSS_STATUS | `icex_tracker.cpp` | The vehicle's status, received from it over acomms **[code]** | triggers a fix from the travel times recorded for that transmission |
| `lamss::core::groups::node_report` | Goby interprocess | lamss::core::LegacyNodeReport | `icex_tracker.cpp` | Buoy positions (`h1`...) and the camp's (`camp_name`) **[code]** | buoy reports older than `beacon_position_expire` are not used |
| `lamss::icex::groups::icex_selection_request` | Goby interprocess | lamss::icex::TransmitSelection | `icex_tracker.cpp` | Which buoy transmits and which receive layer to use, manual or from the optimizer **[code]** |  |
| `lamss::virtual_ocean::groups::transmission_grp_vel` | Goby interprocess | lamss::virtual_ocean::TransmitGroupVelocity | `icex_tracker.cpp` | Group velocity per path, from uSimModemRange **[code]** | outside `min_group_velocity`...`max_group_velocity` it is ignored; without one, `avg_sound_speed` is used |
| `[this](const lamss::core::NamedModemTransmission& indexed_message) { if (indexed_message.index() == mm_index) { if (indexed_message.msg().type() == goby::acomms::protobuf::ModemTransmission::ACK) { goby::glog.is_debug1() && goby::glog << group(glog_thread_group_) << "Received ACK (ignoring, as this is handled " "directly by the MicroModem drivers)" << std::endl; return; } goby::glog.is_debug1() && goby::glog << group(glog_thread_group_) << "Received data to transmit" << std::endl; goby::acomms::protobuf::ModemTransmission msg = indexed_message.msg(); last_udp_frame_start_ = msg.frame_start(); goby::glog.is_debug2() && goby::glog << group(glog_thread_group_) << "Data: " << msg.ShortDebugString() << std::endl; msg.set_src(cfg().modem_id()); if (msg.frame_size() == 1) { data_buffer_ = msg.frame(0); } else if (msg.frame_size() == 0) { goby::glog.is_warn() && goby::glog << "Received transmit with no data" << std::endl; return; } else { goby::glog.is_warn() && goby::glog << "Received transmit with more than one data " "frame: not supported by icex_tracker" << std::endl; return; } if (mm_index == hydrohole_index) { if (msg.type() == goby::acomms::protobuf::ModemTransmission::DRIVER_SPECIFIC && msg.GetExtension(goby::acomms::micromodem::protobuf::transmission) .type() == goby::acomms::micromodem::protobuf::MICROMODEM_FLEXIBLE_DATA) { msg.set_type(goby::acomms::protobuf::ModemTransmission::DATA); } } else { const int max_mm_app_ack_size = 21; msg.set_max_frame_bytes(msg.max_frame_bytes() + max_mm_app_ack_size); } msg.clear_frame(); if (driver_running()) driver_->handle_initiate_transmission(msg); } }` (built at run time) | MOOS |  | `micromodem_thread.h` |  | name built at run time |
| `[this](const goby::acomms::protobuf::DriverConfig& cfg) { if (driver_running()) driver_->update_cfg(cfg); }` (built at run time) | MOOS |  | `micromodem_thread.h` |  | name built at run time |
<!-- END GENERATED subscribes -->

### Publishes

<!-- BEGIN GENERATED publishes -->
| Name | Transport | Type / format | Where | Meaning | Notes |
|---|---|---|---|---|---|
| `lamss::core::groups::node_report_out` | Goby interprocess |  | `icex_tracker.cpp` | Node reports for the hydrohole and for each fix (`veh<id>_track_<n>bcn`) **[code]** |  |
| `lamss::icex::groups::icex_tracker_mm_cfg` | Goby interthread |  | `icex_tracker.cpp` |  |  |
| `lamss::icex::groups::icex_transmit_change_notification` | Goby interprocess |  | `icex_tracker.cpp` | The transmit and receive selection now in use, with each receiver's depth **[code]** |  |
| `lamss::icex::groups::icex_tracker_udp_tx` | Goby interthread |  | `icex_tracker.cpp` |  |  |
| `lamss::icex::groups::icex_tracker_mm_tx` | Goby interprocess | lamss::core::NamedModemTransmission | `icex_tracker.cpp` |  |  |
| `lamss::core::groups::pAcommsHandler_multiplex` | Goby interprocess | lamss::icex::TrackingResult | `icex_tracker.cpp` | `TrackingResult`: the vehicle's position correction, camp drift and buoy positions, for pAcommsHandler to send **[code]** | sent when the fix used more beacons than the last one for that transmission |
| `goby::middleware::map::groups::feature` | Goby interprocess | goby.middleware.protobuf.map.Feature | `icex_tracker.cpp` | Range circles per buoy and each fix with its 95 % error ellipse, for goby_liaison's map **[code]** | with goby3's map features only; layers ICEX ranges and ICEX fixes |
| `lamss::core::groups::view_geometry` | Goby interprocess | lamss::core::VIEW_SEGLIST | `icex_tracker.cpp` | Range circles per beacon and the fix's 95 % error ellipse **[code]** | without goby3's map features, for pMarineViewer |
| `index_msg` (built at run time) | MOOS |  | `micromodem_thread.h` |  | name built at run time |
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
| `topside_modem_id` | uint32 |  | yes |  |
| `vehicle_modem_id` | repeated uint32 |  | no |  |
| `udp` | UDPPointToPointConfig |  | no |  |
| `driver_cfg` | repeated DriverConfig |  | no |  |
| `initial_tx_rx` | TransmitSelection |  | no |  |
| `omit_range_index` | repeated uint32 |  | no |  |
| `start_modems` | bool | `true` | no |  |
| `drawing_tag` | string |  | no |  |
| `beacon_position_expire` | double | `60` | no |  |
| `avg_sound_speed` | double | `1500` | no |  |
| `camp_history_elements` | int32 | `5` | no |  |
| `camp_name` | string | `sea_dragon` | no |  |
| `hydrohole_dx` | double |  | yes |  |
| `hydrohole_dy` | double |  | yes |  |
| `hydrohole_depth` | double |  | no |  |
| `beacon_depth` | repeated BeaconDepth |  | no |  |
| `bypass_setting_receive_mask` | bool | `false` | no |  |
| `ellipse_num_points` | int32 | `60` | no |  |
| `modem_id_lookup_path` | string |  | no |  |
| `two_modem_stdev` | double |  | yes |  |
| `min_lbl_stdev` | double |  | yes |  |
| `min_group_velocity` | double | `1000` | no |  |
| `max_group_velocity` | double | `2000` | no |  |
| `owtt_offset` | double | `0` | no |  |
<!-- END GENERATED config -->

Example (from `<app>.moos` / `<app> -e`):

```
ProcessConfig = <app>
{
}
```

### Files, devices and external programs

- Micro-Modems through serial ports, or UDP drivers in simulation, one per `driver_cfg` (four buoys and an optional hydrohole) **[code]**.
- A UDP link to the topside pAcommsHandler's UDP driver (`udp`) **[code]**.
- `modem_id_lookup_path`: Goby's modem ID lookup file, to turn uSimModemRange's node names into modem IDs **[code]**.

## Behaviour

- pAcommsHandler's outgoing frames go out on the modem of the selected transmit buoy; frames received on any modem go back to pAcommsHandler **[code]**.
- When a vehicle's TDMA slot starts, its travel times are cleared; each PPS-synchronous reception from it then records a one-way travel time per buoy, plus `owtt_offset` **[code]**.
- When the vehicle's `LAMSS_STATUS` arrives, each travel time becomes a range (times the group velocity for that path) and the fix is the least-squares position nearest the vehicle's reported one (`lamss_icex_trilateration`). Its error is the largest distance to any range circle, `two_modem_stdev` with two beacons, and at least `min_lbl_stdev` **[code]**.
- A fix is recomputed for the same transmission only when more beacons have reported **[code]**.
- With goby3's map features it draws on goby_liaison's map (`goby::middleware::map::feature`): a circle per buoy for each fix on the **ICEX ranges** layer, labelled with the one-way travel time and range and dashed when the range used `avg_sound_speed`, and the fix with its 95 % error ellipse on **ICEX fixes**. They belong to the vehicle (its modem ID lookup name), last 60 s, and are cleared at the start of the vehicle's next slot. Without map features the same circles and ellipses go to `view_geometry` for pMarineViewer **[code]**.
- *This item written by Claude.* A transmission that only one modem heard gives no fix, but the vehicle still gets a `TrackingResult`, with the camp's (hydrohole's) position and drift and no correction; in `icex20` that is Macrura on its 25 kHz modem, which only the hydrohole hears **[test]**. `omit_range_index` (`omit_hydrohole` in the `icex_tracker` component) leaves a modem's ranges out **[code]**.
- The transmit selection switches the buoy modems' receive channels between the 30 m and deep layers by NVRAM (not with netsim, `bypass_setting_receive_mask`) **[code]**.

## Running it

No mission component launches it yet; the `icex20` cruise will. `lamss_icex_trilateration_test` checks its trilateration on synthetic geometry and reproduces, to within 1 cm, all 90 fixes it made in two ICEX20 topside logs when it still used Python **[test]**.

## Running on a recording

*This section written by Claude*

With `start_modems: false` it starts no modem drivers and no UDP link to pAcommsHandler, and takes the buoys' receptions from `icex_tracker_mm_rx` on interprocess, as a recording plays them; `driver_cfg` then only names the modems and the driver type they were recorded with (`DRIVER_WHOI_MICROMODEM` at sea, where the travel time is the reception time less the slot start plus 1 s; `DRIVER_UDP` in simulation, where it is netsim's). It transmits nothing: its `TrackingResult`s go to `pAcommsHandler_multiplex`, which no pAcommsHandler reads in a replay. `drawing_tag` is appended to its map features, layers and node reports so they stand beside the recorded ones. `lm m replay icex20 --from <instance> --rerun tracker` runs it this way, and `python3 -m lamss_icex.compare_tracking` compares its fixes with the recorded ones **[code]**.

## Known issues and open questions

- The page generator cannot read the template-dependent publish and subscribe calls in `micromodem_thread.h`, which the last rows show; they are the per-modem receptions (`icex_tracker_mm_rx`), raw modem traffic (`acomms_raw_in`, `acomms_raw_out`), the frames to transmit (`icex_tracker_mm_tx`) and driver reconfiguration (`icex_tracker_mm_cfg`).
- Field options (Micro-Modem NVRAM, PPS clock checks) stay, but M3 runs it only in simulation.

## History

From `lamss-shared/src/goby/icex_tracker`, first committed 2019-08-19 by Toby Schneider; the trilateration was added in Python (scipy) by Supun Randeni. Out of the LAMSS build since December 2023. Ported with its history; the octoport and socat scripts for modem hardware were left out. The Python trilateration and OpenCV ellipse are replaced by `lamss_icex_trilateration` (C++), which matches the Python's fixes on two ICEX20 topside logs to within 8 mm; the vehicle's position comes from `LAMSS_STATUS`'s latitude and longitude, as the message no longer has `nav_x`/`nav_y`.
