# ICEX log conversion

*This section written by Claude*

`liblamss_icex_log_convert.so` and `share/lamss/log_convert/2019-2020-hybrid/icex.yml` turn the Goby side of the 2019-2020 hybrid topside (a `.goby` file beside a MOOS community) into today's types and groups, so that `lamss_log_convert` can write a log that replays into today's gateway plugins, the Liaison ICEX tab and the map with no further translation. The rules were written against the six ICEX 2020 topside sessions of 10-11 March 2020 (plan chapter 12); the MOOS side (alog) has rules of its own.

## Converters

| Name | Does | Arguments |
|---|---|---|
| `icex_retype` | Parses the entry with its recorded descriptor and copies it field by field name into today's type, recursing into submessages; enum values by name, then by number; a submessage whose type kept its full name (Goby's own) is copied as bytes, so Micro-Modem extensions survive. Where local x/y (metres from the datum) became longitude/latitude, converts them with the session datum (`goby::util::UTMGeodesy`) | `type` (required), `group` (default: unchanged), `local_xy: keep` to skip the datum conversion |
| `icex_acomms_config` | `pAcommsHandlerConfig`: renames queue and translator entries to today's types, so the Liaison tab finds them | `group` |
| `icex_queue_size` | `QueueSize`: replaces the 2020 DCCL id with today's, or drops the entry when the type has no current id (2020's 5123-5125 and 5128 are other types' ids today) | `group` |

Fields with a datum conversion: `nav_x`/`nav_y` → `nav_long`/`nav_lat` in `LAMSS_STATUS` and `LAMSS_CONTACT`; `point_x`/`point_y` in place in `VIEW_POINT`, `VIEW_POLYGON` and `VIEW_SEGLIST`. Fields today's type does not have are dropped: `LAMSS_DEPLOY`'s `Trail_Range`, `Trail_Angle`, `Trail_Angle_Type`. Each 2020 `NODE_REPORT` carries x/y beside the lat/lon they came from, and the conversion lands within 1 m of them (`lamss_icex_log_convert_test`).

## Recorded types and their rules

Counts are for the six sessions, in the order `173011`, `183215`, `204450`, `232646`, `184943`, `230306`.

| Group | Recorded type | Today | Rule | Counts |
|---|---|---|---|---|
| `goby::health::*` | `VehicleHealth`, `HealthRequest`, `ProcessHealth` | | drop: health of the 2020 apps; the replay's own apps report theirs | 3216 3155 3308 2400 7088 13704 |
| `goby::log::ProtobufFileDescriptor` | `FileDescriptorProto` | | drop: descriptors, not messages | 29 29 29 28 33 35 |
| `icex_selection_request` | `lamss.icex.protobuf.TransmitSelection` | `lamss.icex.TransmitSelection` | rename | 2 2 2 1 10 43 |
| `icex_tracker_mm_rx`, `icex_tracker_mm_tx` | `lamss.protobuf.NamedModemTransmission` | `lamss.core.NamedModemTransmission` | rename | 637 620 715 359 3062 7213 |
| `icex_transmit_change_notification` | `lamss.icex.protobuf.TransmitChangeNotification` | `lamss.icex.TransmitChangeNotification` | rename | 3 3 3 2 11 44 |
| `lamss::goby::pAcommsHandler_multiplex` | `LAMSS_DEPLOY` | `lamss.autonomy.LAMSS_DEPLOY` | `icex_retype`: trail fields removed, `Deploy_X`/`Deploy_Y` now in a oneof | 0 2 0 0 6 10 |
| | `LAMSS_ENVIRONMENT_UPDATE` | `lamss.core.LAMSS_ENVIRONMENT_UPDATE` | rename | 0 0 0 0 3 3 |
| | `lamss.icex.protobuf.TrackingResult` | `lamss.icex.TrackingResult` | rename | 90 98 154 72 185 554 |
| | `lamss.icex.protobuf.VehicleTransmitSelection` | `lamss.icex.VehicleTransmitSelection` | rename | 0 0 0 0 2 0 |
| `lamss::groups::hydroman_health` | `lamss.hydroman.protobuf.HydromanHealth` | none | drop: no current type or consumer; the vehicle's health is in its own log | 0 0 0 0 60 70 |
| `lamss::icex::acomms_config_request` | `CSTR` | | drop: the replay's Liaison tab sends its own | 2 5 4 1 3 5 |
| `lamss::icex::acomms_config_response` | `goby.apps.moos.protobuf.pAcommsHandlerConfig` | same | `icex_acomms_config` | 2 4 4 1 3 5 |
| `lamss::icex::acomms_modem_receive`, `lamss::moos::ACOMMS_MAC_SLOT_START` | `goby.acomms.protobuf.ModemTransmission` | same | kept (no rule) | 482 438 523 323 1853 4217 |
| `lamss::icex::acomms_queue_flush` | `goby.acomms.protobuf.QueueFlush` | | drop: a command to pAcommsHandler | 0 0 0 0 1 0 |
| `lamss::icex::acomms_queue_receive` | `LAMSS_STATUS` | `lamss.core.LAMSS_STATUS` | `icex_retype`: x/y → lon/lat | 141 141 180 107 311 802 |
| | `LAMSS_CONTACT` | `lamss.sonar.LAMSS_CONTACT` | `icex_retype`: x/y → lon/lat (`ael_x`/`ael_y` stay local) | 0 0 0 0 0 211 |
| | `VIEW_POINT`, `VIEW_POLYGON`, `VIEW_SEGLIST` | `lamss.core.VIEW_*` | `icex_retype`: x/y → lon/lat | 0 0 0 0 651 804 |
| | `LAMSS_ENVIRONMENT_UPDATE` | `lamss.core.LAMSS_ENVIRONMENT_UPDATE` | rename | 1 0 1 0 1 1 |
| | `lamss.icex.protobuf.TrackingResult` | `lamss.icex.TrackingResult` | rename | 90 98 154 72 185 554 |
| | `lamss.protobuf.BTR` | `lamss.sonar.BTR` | rename | 0 0 0 0 0 21 |
| | `LAMSS_STATUS_FILL_IN`, `lamss.hydroman.protobuf.HydromanHealth` | none | drop: no current type; only the 2020 queue table showed them | 140 140 180 107 434 996 |
| `lamss::icex::acomms_queue_size` | `goby.acomms.protobuf.QueueSize` | same | `icex_queue_size` (10 of the 30 queues keep a bar) | 1036 1019 1145 784 2211 4434 |
| `lamss::icex::optimizer_data` | `lamss.protobuf.ICEXOptimizerData` | `lamss.icex.ICEXOptimizerData` | `icex_retype`: its `ObjFuncRequest`/`Response` and `LAMSS_STATUS` changed | 119 117 123 89 263 510 |
| `lamss::moos::ACOMMS_ACK_ORIGINAL`, `lamss::moos::ACOMMS_EXPIRE` | `LAMSS_DEPLOY`, `LAMSS_ENVIRONMENT_UPDATE`, `VehicleTransmitSelection` | as above | as above | 1 1 1 0 10 10 |
| `lamss::moos::LAMSS_STATUS_IN` | `LAMSS_STATUS` | `lamss.core.LAMSS_STATUS` | `icex_retype`: x/y → lon/lat, which the tracker and optimizer read today | 141 141 180 107 311 802 |
| `lamss::moos::NODE_REPORT` | `lamss.protobuf.LegacyNodeReport` | `lamss.core.LegacyNodeReport` | rename | 6082 5981 6100 3279 9802 19631 |
| `lamss::moos::NODE_REPORT::out` | `lamss.protobuf.LegacyNodeReport` | `lamss.core.LegacyNodeReport` on `lamss::replay::reference::lamss::moos::NODE_REPORT::out` | rename and move: the gateway would post it to MOOS and publish it again on `lamss::moos::NODE_REPORT`, where the recorded copy already is | 1875 1849 1993 1403 4132 8198 |
| `lamss::moos::TRANSMISSION_GRP_VEL` | `TransmitGroupVelocity` | `lamss.virtual_ocean.TransmitGroupVelocity` | rename | 3520 3421 3470 2357 7279 14116 |
| `lamss::moos::acomms_raw_in`, `acomms_raw_out` | `lamss.protobuf.NamedModemRaw` | `lamss.core.NamedModemRaw` | rename | 5676 5696 5785 3165 10258 24676 |
| `lamss::moos::view_geometry` | `VIEW_SEGLIST` | `lamss.core.VIEW_SEGLIST` | rename: the tracker's error ellipses, local x/y as the gateway reads them today | 447 449 525 339 975 2084 |
| | `lamss.protobuf.ViewCircle` | `lamss.core.ViewCircle` | rename: the tracker's range circles, local x/y | 699 720 750 519 1652 4251 |
| `lamss::objfunc_request` | `ObjFuncRequest` | `netsim.protobuf.ObjFuncRequest` | `icex_retype`: same numbers, but `contact` and `Receiver.depth` are no longer required | 89 81 117 69 143 282 |
| `lamss::objfunc_response` | `ObjFuncResponse` | `netsim.protobuf.ObjFuncResponse` | `icex_retype`: `Receiver` renumbered (`depth` 3 → 4, `metric_db` 4 → 5, `snr` 5 → 6, `mpp` 6 → 7; 3 is `delay` today) | 88 81 117 69 143 282 |

Totals per session: renamed 19123 18937 19653 11568 37561 81392; converted 1616 1587 1866 1226 4048 8149; kept 482 438 523 323 1853 4217; dropped 3387 3329 3521 2536 7619 14810.

Every rename names a type whose recorded fields are identical (number, name, type, label, enum values), and every kept Goby type still has the recorded fields; `lamss_icex_log_convert_test` checks both against the recorded descriptors.

Unqualified names in the 2020 logs were messages without a package, generated from the MOOS-era DCCL XML: `LAMSS_STATUS`, `LAMSS_STATUS_FILL_IN`, `LAMSS_CONTACT`, `LAMSS_DEPLOY`, `LAMSS_ENVIRONMENT_UPDATE`, `VIEW_POINT`, `VIEW_POLYGON`, `VIEW_SEGLIST` and netsim's `TransmitGroupVelocity`, `ObjFuncRequest`, `ObjFuncResponse` (the last two now `netsim.protobuf`, the first in `lamss.virtual_ocean`).

## Replay notes

- The rules leave every recorded group on its live group except `NODE_REPORT::out`. The gateway plugins publish `lamss::moos::NODE_REPORT`, `LAMSS_STATUS_IN`, `ACOMMS_*`, `hydroman_health` and the Liaison tab's `acomms_*` groups from MOOS variables, so a replay that also carries those variables from the alog into the MOOSDB publishes them twice.
- `lamss::goby::pAcommsHandler_multiplex`, `objfunc_request` and `icex_transmit_change_notification` reach MOOS through the gateways in replay; no app reads them there with acomms and the virtual ocean absent.
- The map's node positions (`node_status`) and features are not generated here; core's rules come first and may convert `NODE_REPORT` and the view messages for the map.
