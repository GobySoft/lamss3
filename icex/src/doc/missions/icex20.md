# ICEX20 cruise

*This page written by Claude*

`icex20` simulates ICEX 2020 in the Beaufort Sea: *Macrura* under the ice, tracked from Ice Camp *Sea Dragon* by four ice buoys about 1.5 km from the camp. The camp's tracker times each of Macrura's acoustic transmissions at the buoys, trilaterates it, and sends the correction back as a `TrackingResult`. It is M3 of [plan 10](../../../../core/src/doc/plan/claude/10-milestone-mbat-macrura.md). On Macrura, the camp's position in each result moves the op region and abort point with the ice, and in `icex20 hydroman` the corrections go to HydroMAN.

```sh
lamss toolbox activate icex       # needs hydroman, mit, virtual_ocean, sonar, autonomy
lm m sim icex20
lm m test icex20                  # about 2 minutes
lm m sim icex20 hydroman          # Macrura navigating with HydroMAN 3, corrected by the tracking range
```

| Concept | Class | Notes |
|---|---|---|
| Cruise | [`icex20`](../../../missions/cruise/icex20/icex20.py) | datum 71.17911 N, 142.40474 W (the camp's on 2020-03-10, from its pAcommsHandler configuration); op box ±5 km; 15 s slots, the camp then Macrura (`icex.slots_25khz` when Macrura transmits at 25 kHz); `icex.buoys` and `icex.hydrohole`, the 2020 simulation's buoy positions and depths; `acomms.network`, the modems the tracker drives |
| Fleet | [`icex_camp`](../../../missions/fleet/icex_camp/icex_camp.py) | `sea_dragon`, `macrura` (topside `sea_dragon`) |
| Platform | [`sea_dragon`](../../../missions/platform/topside/sea_dragon/sea_dragon.py) | the camp: modem 1, and the whole tracking range in simulation, with a second, 25 kHz acoustic network (below) |
| Platform | [`macrura_ice`](../../../missions/platform/auv/macrura_ice/macrura_ice.py), named `macrura` | `mit`'s Macrura with `netsim` acomms, without the towed array, with [pICEXNav](../apps/pICEXNav.md) following the camp and swapping its modems (below), a 25 kHz listen modem (14), and its altitude up to the ice: the frontseat simulator's `ice.track` and `auv_behaviors`' `inverted_dvl` keep it at least 6 m below 2 m of rough ice |
| Environment | [`beaufort_sea`](../../../missions/environment/arctic/beaufort_sea/beaufort_sea.py) | ETOPO1 bathymetry (`arctic/beaufort_sea/etopo1/etopo1_bedrock.nc`; 2,700 m at the camp) and the ICEX ITP EEOF set of March 2013 (`arctic/beaufort_sea/eeof/eeof_itp_Mar2013.nc`) from the `lamss-virtual-ocean` bucket; the topside gets `bathymetry` and `svp_ocean_model` for the acoustic network |

## The tracking range

*This section written by Claude*

```mermaid
flowchart LR
  pa[pAcommsHandler<br/>sea_dragon] -- UDP --> tr[lamss_icex_tracker]
  tr -- UDP drivers<br/>h1..h4 --> ns[netsim_udp]
  tr -- UDP driver<br/>hydrohole --> ns25[netsim_udp_25khz]
  ns <-- 10 kHz --> mac[macrura<br/>pAcommsHandler]
  ns25 <-- 25 kHz --> mac
  sim[uSimICEXMotion] -- buoy and camp<br/>NODE_REPORTs --> tr
  sim --> nm[iNetSimManager x5] --> man[netsim_manager]
  rng[uSimModemRange] -- group velocities<br/>pMOOSLink --> tr
  opt[lamss_icex_optimizer] -- objfunc<br/>pMOOSLink --> net[uSimModemNetwork]
  tr -- TrackingResult --> pa
  tr -- ranges and fixes --> map[goby_liaison map]
  subgraph net_sim [sea_dragon net_sim]
    ns
    ns25
    man
    rng
    net
  end
```

Sea Dragon's main subsystem runs the camp and buoys (`icex_sim`), the tracker (`icex_tracker`) and the optimizer (`icex_optimizer`); its `net_sim` subsystem runs the acoustic network (`net_sim` with `bellhop`, and the environment's `bathymetry` and `svp_ocean_model`) and uSimModemRange (`modem_range`), as the MIT topside's `netsim` variant does, so netsim's reports of each modem by ID stay out of main. pMOOSLink brings `TRANSMISSION_GRP_VEL` and `PERFORMANCE_RESPONSE` into main and takes `PERFORMANCE_REQUEST` to net_sim. Main's pAcommsHandler's driver sends to the tracker (`acomms` of type `tracker`), which transmits on the selected buoy's modem; the modems are UDP drivers to netsim_udp, which writes each reception's one-way travel time. Its interprocess component loads virtual_ocean's and icex's gateway plugins, for the group velocities, the optimizer's requests and the hydrophone depths.

- **Buoys:** uSimICEXMotion moves the four buoys with the camp, which drifts at 0.015 m/s towards 186°, and posts each one's position on `NODE_REPORT` as their GPS did, and on `NODE_REPORT_HYDROPHONE_<n>` for its iNetSimManager. The tracker reports the hydrohole's.
- **Ranges:** each travel time times uSimModemRange's group velocity for that path (about 1,435 m/s here), or `avg_sound_speed` (1,430 m/s, as in 2020) without one.
- **Map:** with goby3's map features (the `continuous` packages), the tracker draws on goby_liaison's map. The **ICEX ranges** layer has a circle per buoy for each fix, labelled with its one-way travel time and range, dashed when the range used `avg_sound_speed`; **ICEX fixes** has each fix and its 95 % error ellipse, labelled with the number of buoys and the error. Both clear at the start of the vehicle's next slot. Without map features it publishes the circles and ellipses for pMarineViewer instead.
- *This item written by Claude.* **ICEX tab:** with the `gui` toolbox active, Sea Dragon's goby_liaison also has the [ICEXAcomms tab](../libraries/liaison.md): pAcommsHandler's queues, MAC cycle and driver, and each tracker modem's last transmission and reception.
- **Hydrohole:** its modem is a 25 kHz one, as in 2020, on a network of its own (below). It hears Macrura only when Macrura transmits on its 25 kHz modem, so its ranges are kept (`omit_hydrohole` false): they cannot mix with the buoys' 10 kHz ones.

## Transmitting at 25 kHz

*This section written by Claude*

In 2020 the camp could move Macrura's transmissions from its 10 kHz modem, which the buoys hear, to its 25 kHz one, which only the hydrohole's modem hears, and back. `icex20` simulates both bands:

- **Two networks:** Sea Dragon's `net_sim` has a second network, `25khz` (`networks`), relayed by `netsim_udp_25khz`. The hydrohole's modem is on it (its `acomms.network` entry's `netsim_network`), as is Macrura's listen modem, ID 14 (its modem ID plus 10, as in 2020), which the `netsim` acomms' `listen` adds as a UDP listen driver of Macrura's pAcommsHandler. The 25 kHz modem also takes packets for ID 4, Macrura's own, which it uses once it is the primary. Both networks share netsim_manager and uSimModemNetwork's 10 kHz propagation; only who hears whom differs.
- **The selection:** the operator sends `lamss.icex.VehicleTransmitSelection` (DCCL 5134) from Liaison's Commander on the camp, to the vehicle's modem ID (`dest`), with `TRANSMIT_25KHZ` or `TRANSMIT_10KHZ`. It goes over acomms with an ack, like `LAMSS_DEPLOY`, and arrives on Macrura as `ICEX_VEHICLE_TRANSMIT_SELECTION_IN`.
- **The swap:** [pICEXNav](../apps/pICEXNav.md) (`transmit_swap`) posts `ACOMMS_DRIVER_RESET`, on which pAcommsHandler (`swap_on_reset`: `MOVE_LISTEN_DRIVER_TO_PRIMARY`) makes the 25 kHz driver its primary, with modem ID 4, and the 10 kHz one its listen driver, with ID 14. It posts the cycle for the new modem as `ACOMMS_MAC_CYCLE_UPDATE`: the cruise's `acomms.slots` at 10 kHz, and `icex.slots_25khz` at 25 kHz, in which Macrura's slot is addressed to the hydrohole (16) instead of the camp (1). The 10 kHz driver keeps listening, so the camp's slots still reach Macrura and the camp can move it back.
- **The tracker at 25 kHz:** only the hydrohole hears Macrura, so there are no fixes, but the tracker still sends Macrura a `TrackingResult` with the camp's position and no correction, which keeps the op region following the camp. `LAMSS_STATUS` is broadcast, so the hydrohole's modem passes it to the camp in Macrura's 25 kHz slots.

The tracker's own `TransmitSelection`, which it confirms as `TransmitChangeNotification` at startup and on each change, is the buoys' choice of transmitting buoy and receive depths, and is unrelated to this. 2020's pViewMessage could also send view messages to the hydrohole while Macrura was at 25 kHz; `icex20` sends none over acomms, so that switch is not ported.

## Following the camp

*This section written by Claude*

The op box (±5 km) is about the camp, which drifts. As in 2020, Macrura moves its op region, abort point and deploy patterns with the camp. The camp is icex's: autonomy's pLamssMissionManager only follows a generic moving point (`follow_reference`, its `dynamic_opregion`):

- [pICEXNav](../apps/pICEXNav.md) posts the hydrohole's position and the camp's drift (the tracker's `hydrohole_drift`) from each `TrackingResult` for Macrura as `OPERATION_REFERENCE`.
- pLamssMissionManager carries the camp forward by that drift and, every `follow_reference.period` (600 s), posts the op box shifted by the camp's movement since its first fix as `OPREGION_UPDATE`, which pHelmIvP's `BHV_OpRegion` takes as `updates`. The abort and homing point is the camp plus the abort offset (50, 50 m).
- A fix that also corrected Macrura's position counts as a GPS fix, so Macrura under the ice does not abort for want of GPS while the tracking range reaches it.

The 2020 cruise used `BHV_OpRegion_ICEX`, a copy of MOOS-IvP's `BHV_OpRegion` that replaced the polygon on each update rather than adding to it; MOOS-IvP's own behaviour now does the same, so it is not ported.

## HydroMAN under the ice

*This section written by Claude*

`icex20 hydroman` gives Macrura ([`macrura_ice_hydroman`](../../../missions/platform/auv/macrura_ice/macrura_ice_hydroman.py), which replaces the mbat `hydroman` variant it would otherwise inherit) a `nav` subsystem with HydroMAN 3, as in ICEX20:

- **Ice-tracking DVL:** the simulated DVL (`dvl_sim` with `ice_tracking`) looks up and measures Macrura's velocity relative to the ice, which drifts as the environment's `ice` says (0.015 m/s towards 186°); HydroMAN runs with `ice_tracking`.
- **Tracking fixes:** [pICEXNav](../apps/pICEXNav.md) (`icex_nav`) turns each `TrackingResult` into `HYDROMAN_ICEX_TRACK_UPDATE`: the correction added to HydroMAN's solution at the transmit time. iHydroMAN_LAMSS passes it to HydroMAN, which logs it as `TRACK_UPDATE` and how far its solution was from it as `HYDROMAN_VS_TRACKER`.
- **Camp drift:** pICEXNav also posts the camp's drift from the same message as `ICECAMP_DRIFT`, in the form HydroMAN 3's pHM_DVLProcessor reads; a pMOOSLink takes it into the `nav` subsystem. `TrackingResult` carries the drift to 0.01 m/s, so 0.015 m/s arrives as 0.01.

## Acceptance
*This section written by Claude*

M3's acceptance run puts Macrura under the ice in `icex20 hydroman` for eight minutes, with the ice drifting at 0.1 m/s, and runs it twice:

| | Corrected | Uncorrected |
|---|---|---|
| Test | `lamss_icex_mission_icex20_acceptance` | `lamss_icex_mission_icex20_acceptance_uncorrected` |
| HydroMAN gets | the tracking range's fixes and the camp's drift | neither (`icex_nav.hydroman=false`) |
| HydroMAN's error, under the ice | median 1–2 m, at most 9–15 m | the ice's drift: about 50 m at the end |

In both, [`acceptance.yml`](../../test/mission_icex20/acceptance.yml) switches the optimizer to automatic mode, as the operator would from Liaison, and expects it to move the transmitter off `h1` as Macrura goes round its loiter (to `h2` and then `h4`, after two to three minutes), and Macrura not to come above 5 m. `lamss_icex_mission_icex20_acceptance_nav` (`check_acceptance.py`) then compares HydroMAN's solution (`HYDROMAN_NAV_DATA`) with where Macrura was (the frontseat simulator's `TRUE_X`/`TRUE_Y`) while deeper than 5 m: with the corrections the error must stay under 25 m once the first fix has arrived, and without them it must end over 30 m. The tracker's fixes are within about 7 m of the truth.

HydroMAN rates its own position (about 2.5 m) far better than a fix's (6 to 11 m), so it takes only about a seventh of each fix. After some turns its solution runs about 0.1 m/s off the DVL's velocity, which is itself within 0.02 m/s of the truth; with a fix every 30 s that error grows to about 15 m before the fixes hold it (it would settle near 18 m), hence the 25 m bound. Whether HydroMAN should weight the fixes more, or why its velocity leaves the DVL's, is HydroMAN's tuning, not the tracker's.

The ice drifts much faster than ICEX20's 0.015 m/s so that the uncorrected error shows within a run of a few minutes.

```sh
ctest --test-dir build -R icex20_acceptance   # about 20 minutes
```

## Replay

*This section written by Claude*

`lm m replay icex20 --from <instance>` plays back what an `icex20` instance recorded: sea_dragon and Macrura run only gobyd, the MOOSDB and gateway, the logger, coroner, pViewMessage, goby_liaison and `goby_playback`, with no tracker, optimizer, simulator or acomms. Sea_dragon's Liaison then draws the recorded tracking range: the camp, the buoys and Macrura from their `node_status`, the tracker's fixes and ranges and Macrura's helm objects from their map features, and its ICEXAcomms tab fills from the recorded queue, MAC, driver and tracker traffic. The tab asks pAcommsHandler for its configuration when it opens; in a replay icex's gateway plugin answers with the configuration it last saw played, and in a live mission it asks pAcommsHandler once it starts, so that every recording has one. The Commander offers no commands in a replay. `lamss_icex_mission_icex20_replay` checks that every message recorded by `lamss_icex_mission_icex20` is played again, and `lamss_icex_mission_icex20_replay_display` runs [`replay_display.yml`](../../test/mission_icex20/replay_display.yml) against the replay: the map's positions and features on sea_dragon, the ICEX tab's traffic and the recorded pAcommsHandler configuration.

## Replaying the paper's sessions

*This section written by Claude*

Six variants are the sessions of the 2020 UComms paper on the tracking range, recorded in the [`2020-03-icex20`](../../../cruise-data/2020-03-icex20/README.md) cruise data. Each is a [`Recording`](../../../../docs/missions/concepts.md#recordings) in [`icex20_recordings.py`](../../../missions/cruise/icex20/icex20_recordings.py), with the session's datum and the start times of its logs from the cruise's `manifest.yml`.

```sh
lm m replay icex20 untethered             # converts the session's logs on first use, then plays them
lm m replay icex20 fixed_h1_updated --rate 4 --start-from 1800
lm m list icex20 tethered --mode replay   # what runs: no tracker, optimizer, simulators or acomms
```

| Variant | Topside session | Played as `macrura` | Datum | What it was |
|---|---|---|---|---|
| `fixed_h1_updated` | `20200310T173011` (60 min) | `macrura-emulator` `20200310T173014` | 71.17911 N, 142.40474 W | buoy h1 (modem at 90 m) as the vehicle; updated sound speed profile |
| `fixed_h1_baseline` | `20200310T183215` (59 min) | `macrura-emulator` `20200310T183215` | the same | buoy h1; baseline profile |
| `fixed_h2_updated` | `20200310T204450` (61 min) | `macrura-emulator` `20200310T204506` | the same | buoy h2 (modem at 30 m); updated profile |
| `fixed_h2_baseline` | `20200310T232646` (44 min) | `macrura-emulator` `20200310T232812` | the same | buoy h2; baseline profile |
| `tethered` | `20200311T184943` (2 h 12) | `macrura` `20200311T183227` | 71.17733 N, 142.40413 W | the vehicle, tethered loiter and recovery |
| `untethered` | `20200311T230306` (4 h 15) | `macrura` `20200311T233013` | the same | the vehicle's untethered run |

On 10 March a laptop at the camp ran a MOOS community named macrura that drove one buoy's modem at a fixed depth (90 m: h1; 30 m: h2), so in those four sessions `macrura` on the map is that buoy, and the map says which beside it. Each node's log is aligned to the topside session's start: the vehicle's log of `tethered` begins 17 minutes earlier, and that much of it is skipped; in `untethered` the vehicle appears 27 minutes in. A log plays to its own end, so the vehicle's often outlasts the topside's.

In replay Sea Dragon runs gobyd and the MOOSDB with its gateway (with virtual_ocean's and icex's plugins, and the replay plugin that posts the recorded MOOS variables), health, logging, pViewMessage, goby_liaison with the ICEX tab, and the Display Center; Macrura runs the same without the Display Center. The tracker, optimizer, `icex_sim`, the `net_sim` subsystem and every acomms, helm, frontseat and simulator component are absent.

## Testing

*This section written by Claude*

[`icex20.yml`](../../../missions/cruise/icex20/test/icex20.yml) checks that the buoys report, that uSimModemRange's group velocities are between 1,400 and 1,480 m/s, that the tracker sends Macrura a `TrackingResult` from three or more buoys, and that the optimizer reports. `lamss_icex_mission_icex20` runs it, and `lamss_icex_mission_icex20_tracking` then checks that the median distance from those fixes to where Macrura reported itself is under 10 m (about 1 m in practice) and, with map features, that the tracker drew its ranges and fixes. `lamss_icex_mission_icex20_camp` runs it with the ice drifting at 0.5 m/s and the op region posted every 30 s, and `lamss_icex_mission_icex20_camp_following` then checks from Macrura's main log that the last op region is the op box moved by the camp's movement (over 10 m), and the homing point the camp plus the abort offset, to within 3 m, and that Macrura's altitude below 5 m is to the ice (its depth less its altitude 2.5–3.5 m in the median: 2 m of ice and 1 m of roughness). `lamss_icex_mission_icex20_transmit_25khz` runs [`transmit_25khz.yml`](../../test/mission_icex20/transmit_25khz.yml): the camp moves Macrura to 25 kHz, the test checks that pAcommsHandler swapped its drivers' modem IDs and that Macrura's slot is addressed to the hydrohole, that the hydrohole hears Macrura, the camp gets its `LAMSS_STATUS` and the tracker sends it the camp's position without a fix, then moves it back and expects a fix from the buoys again (about 2 minutes). `lamss_icex_mission_icex20_hydroman` runs the same test as `lamss_icex_mission_icex20` on `icex20 hydroman`, and `lamss_icex_mission_icex20_hydroman_nav` then checks from the `nav` subsystem's log that HydroMAN took at least three fixes, stayed within 10 m of them in the median (about 1 m in practice) and received the camp's drift. `lamss_icex_mission_icex20_recordings` checks the six variants and their replay composition without data, and `lamss_icex_mission_icex20_recording_replay` runs core's `example` cruise for 15 s, puts its log where `lamss data convert` would have written each log of `fixed_h2_updated`, and replays that session with `--check`.
