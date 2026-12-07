# Cruise data replay

*This document written by Claude*

Replaying recorded cruise data in lamss3: a mission that was run at sea years ago appears on the Liaison map as if it were live, and chosen processing apps run again on the recorded inputs so their output can be compared with what ran at sea. The mechanism is general (any cruise, logs from before and after the move to Goby3); the first targets are the February 2016 MBAT test (the all-MOOS era, which is the form of every older cruise), the December 2019 MBAT sea test and the ICEX 2020 sessions behind the UComms 2020 paper "Self-Adapting Under-Ice Integrated Communications and Navigation Network".

This is milestone **M5**. It does not wait for M4 (MOOSDB removed): gates R0–R6 run during the transition, and the last gate, R7, is that the same sessions still replay once the MOOSDB is gone.

## Definition

```sh
lm m replay mbat test_2016                # Macrura's dive of 15 February 2016, on sikuliak's and macrura's Liaison maps
lm m replay mbat sea_test_2019            # the dives of 12 December 2019, with resolution as the topside
lm m replay icex20 untethered             # the paper's untethered run of 11 March 2020
lm m replay icex20 fixed_h1 --rerun tracker,optimizer --rate 4
lm m test icex20 untethered_parity        # tracker re-run against the paper's numbers
```

Success is:

1. Each of the four sessions the paper uses (and the two it has figures for but does not use) plays from the recorded logs onto the Liaison map: buoys, camp, vehicle, tracker fixes and range circles, at the original pace or faster.
2. Part of a log runs through today's `lamss_icex_tracker` and `lamss_icex_optimizer`, and the result is compared with the 2020 output and with the paper's numbers: equal, or different with the difference explained.
3. The same commands work for a log that lamss3 itself recorded, so every future cruise is replayable without further work.

## What the data is

Four data sets were surveyed on 2026-12-04. The owner has confirmed that all of it can be public; the directories marked sanitized had the non-public parts removed before distribution.

| Data set | When | Nodes | Middleware | Size | Use |
|---|---|---|---|---|---|
| MBAT sea test | 6–12 Dec 2019 | `macrura`, `resolution` | vehicle MOOS; topside MOOS + Goby3 | 7 GB | Second target: today's `mbat` cruise, with sonar |
| ICEX 2020 | 9–12 Mar 2020 | `macrura`, `sea_dragon`, four buoys, hydrohole | vehicle MOOS; topside MOOS + Goby3 | 27 GB | The paper's sessions |
| ICEX16 MBAT test | 12, 15 Feb 2016 | `macrura`, `sikuliak` | all MOOS (Goby2 acomms) | 3.8 GB | First target: the all-MOOS era; map, mission states and the array locator |
| ICEX16 lake test | Dec 2015 | simulated `macrura`, tracking range | all MOOS | 4.5 GB | Later, for the tracker |

### The paper's sessions

Topside logs are named by their start time (UTC). The first four rows are 10 March 2020: no vehicle was in the water, and a tracking-range buoy modem at a fixed depth played the vehicle, so the buoy's GPS is ground truth for the tracker.

| Session | Length | What happened | In the paper |
|---|---|---|---|
| `20200310T173011` | 60 min | Buoy 1 (90 m) as the vehicle, updated sound speed profile; receivers shallow, deep from 18:00 | Fig. 5a |
| `20200310T183215` | 59 min | Same geometry, baseline profile; deep from 19:02 | Fig. 4a, 4c |
| `20200310T204450` | 61 min | Buoy 2 (30 m) as the vehicle, updated profile; deep from 21:16 | Fig. 4b, 4d, 5b |
| `20200310T232646` | 44 min | Buoy 2 as the vehicle, baseline profile | figure exists, unused |
| `20200311T184943` | 2 h 12 | Real vehicle, tethered loiter and recovery; 48 tracker fixes used on board | figure exists, unused |
| `20200311T230306` | 4 h 15 | Untethered run, about 11 km and 0–114 m depth; 710 tracker fixes used on board | Fig. 5c, 6, statistics |

The numbers a parity check is compared against, recomputed from the logs with the paper's own recipes (the Octave scripts are in `lamss-shared`, `src/matlab/icex20/`):

| Quantity | Paper | From the log |
|---|---|---|
| Delay between corrections, untethered: mean / min / max | 47.9 / 28 / 150 s | 47.92 / 28 / 150 s |
| Median tracking correction | "low tens of meters" | 3.0 m (`173011`), 29.4 m (`204450`), 23.5 m (`230306`) |
| Packet success, buoy 1 as vehicle, shallow / deep receivers | plotted | 47.6 / 74.1 %, 41.3 / 92.6 %, 25.4 / 48.1 % for buoys 4, 2, 3 |
| Packet success, buoy 2 as vehicle, shallow / deep receivers | plotted | 83.1 / 25.9 %, 44.6 / 56.9 %, 26.2 / 12.1 % for buoys 3, 1, 4 |

Recipes: a tracking correction is `hypot(dx, dy)` of `TrackingResult.vehicle_pos`, keeping the last result per vehicle transmit time, dropping values over 50 m and results after 11,000 s; packet success is good receptions (`receive_stat.mode == 0`) over transmissions per receive layer, excluding the transmitting buoy.

### What was recorded, and how

```mermaid
flowchart LR
  subgraph v [vehicle: macrura]
    valog[".alog (wildcard), ._moos, ._bhv<br/>HydroMAN logs, per-app text"]
  end
  subgraph t [topside: sea_dragon / resolution]
    talog[".alog, ._moos"]
    tgoby[".goby (log version 2)<br/>+ goby_logger text index"]
    ttxt["tracker, optimizer text logs<br/>.h5 exports"]
  end
  v -. acomms .- t
```

- **Topside (2019, 2020)** was a hybrid: one MOOS community beside `gobyd`. Every launch wrote one `.goby` file, one MOOS log directory and a text log per app.
- **The tracker's inputs were Goby messages, never MOOS variables.** `lamss_icex_tracker` drove the modems itself; travel times are `NamedModemTransmission` on the group `icex_tracker_mm_rx`. Its other inputs came through the gateway (`NODE_REPORT`, `TRANSMISSION_GRP_VEL`, `LAMSS_STATUS_IN`, `ACOMMS_MAC_SLOT_START`).
- **The 2019 and 2020 `.goby` files are log version 2.** Goby 3.8.1 decodes them with no extra libraries, because each file embeds its protobuf descriptors (checked: 0 decode failures). Version 2 has no per-entry time, so `goby_playback` emits a whole session in under a second. The times are in `goby_logger_<start>.txt`, one microsecond-stamped line per entry in file order (checked on the smallest and the largest 2020 session: 597 of 597 and 108,533 of 108,533 entries pair up).
- **The vehicle is MOOS only**, in every data set. The correction path is fully logged: `TrackingResult` arrives as `ICEX20_TRACKING_VEHICLE_POS_IN`, becomes `HYDROMAN_ICEX_TRACK_UPDATE`, and `HYDROMAN_FUSED` is the result; `HYDROMAN_VS_TRACKER` is the on-board comparison.
- **The `.h5` files** the paper's figures were made from have a zero time in every group. They are parity references, not replay sources.
- **Configuration** is captured: `._moos` and `._bhv` per session, and each Goby app prints its configuration at the top of its text log. The datum differs per session (the ice drifts; MBAT used two datums in two days), so the datum is a property of the session, not of the cruise.

### What is missing

| Missing | Consequence |
|---|---|
| Raw array recordings (`ACO*.DAT`) for December 2019 and for the sanitized 2020 sessions; the December 2019 ones no longer exist (confirmed 2026-12-04) | The beamformer is not re-run. The sonar parity check starts at its logged output (`BEAM_DATA`) |
| Sonar data in February 2016 (no beam data, bearing tracks all zero) | 2016 is a map and state-machine replay only |
| Vehicle logs behind the four 10 March sessions | By design: the "vehicle" was a buoy. HydroMAN parity is possible only for the two 11 March sessions and the unsanitized runs of 9–10 March |
| Bluefin-side frontseat data for `230306` | INS and DVL for that session come from the backseat log only |
| The 2020 ocean model inputs (EOF basis and bathymetry files) on the drive | The optimizer's predictions are replayed from the log; re-running the virtual ocean uses the files now in the `lamss-virtual-ocean` bucket |
| 2016 lamss protobuf source on the drive | Needed to parse the `@PB[...]` values of that era. It is in the `lamss` repository's history: the tree of 15 February 2016 has `src/lib/lib_lamss_protobuf` with the status, deploy, transit, view and array messages (checked 2026-12-04). The era's descriptor set is built from it at R2 |

## Design

One pipeline for every era. The raw archive never changes; everything that depends on lamss3's current interfaces is derived from it and can be regenerated.

```mermaid
flowchart LR
  raw[("raw archive<br/>S3: scrubbed originals")] --> conv["lamss_log_convert<br/>era rules + session manifest"]
  conv --> cur[("converted log<br/>current .goby, timed,<br/>today's types and groups")]
  own[("lamss3's own logs")] --> player
  cur --> player["goby_playback<br/>pace, time shift, group map"]
  player --> gobyd((gobyd))
  gobyd --> liaison["goby_liaison map<br/>+ ICEX tabs"]
  gobyd --> gw["goby_moos_gateway"] --> moos[("MOOSDB<br/>(until M4)")]
  gobyd --> rerun["re-run apps<br/>tracker, optimizer, ..."]
  moos --> rerunm["re-run MOOS apps<br/>bearing tracker, track manager,<br/>HydroMAN client"]
  rerun --> logger["goby_logger"]
  rerunm --> logger
  logger --> cmp["lamss mission test<br/>parity report"]
  cur --> cmp
```

### Guiding decisions

1. **Convert once, play many times.** Translating an old session is slow and era-specific; playing is generic. The converted log is an ordinary current-format `.goby` file, so a log that lamss3 recorded yesterday needs no conversion and takes the same path.
2. **Convert to today's interfaces, not to yesterday's.** The converted log holds what today's subscribers consume: today's type names on today's groups. Recorded MOOS variables are carried only for consumers that are still MOOS apps. When an app becomes native Goby, its entry in the rules moves from the MOOS list to a typed group and the logs are regenerated; nothing is re-recorded and the archive is untouched. This is what makes replay survive the transition.
3. **Recorded time is shifted to now, at play time.** Goby's simulated time cannot be set to a past date (the reference cancels at warp 1), the tracker drops a buoy position more than 60 s old by the wall clock, and Liaison shows ages against the wall clock. Playback therefore adds one offset to every entry time and to every time field inside the messages, so the session starts "now". The original time is shown from a playback status message.
4. **Nothing that transmits or commands may start.** Replay is a third mission mode with an allow-list, not a variant of `sim`: a component is absent in replay unless it says how it behaves there.
5. **One publisher per group.** When an app is re-run, the recorded copy of its output moves to a reference group, so the map can show both and the comparison has both.

### Converter: `lamss_log_convert`

A C++ app in `core` (it needs Goby's log reader and writer and dynamic protobuf), run by `lamss data convert` and, on demand, by `lm m replay`.

Inputs: the session's files from the archive, the session manifest (nodes, datum, time span, pairing of vehicle and topside logs), and an era rule set.

| Input | Read how |
|---|---|
| `.goby`, log version 2 | Goby's reader with the embedded descriptors, each entry timed from the paired `goby_logger` text line; the converter fails if count, type or size disagree |
| `.goby`, version 3 or later | Passed through |
| `.alog` | Line reader that tolerates binary values with embedded newlines; `@PB[...]` values parsed with the era's descriptor set |
| `._moos` | Datum, modem ids, node names, checked against the manifest |

Rules, by message family (verified against the March 2020 schema):

| Family | Rule |
|---|---|
| `goby.acomms.*` (`ModemTransmission`, Micro-Modem extension) | none |
| `NamedModemTransmission`, `LegacyNodeReport`, `TransmitGroupVelocity`, `TrackingResult`, `TransmitSelection` and the other ICEX selection messages | rename the type (`lamss.protobuf.*`, `lamss.icex.protobuf.*` → `lamss.core.*`, `lamss.icex.*`); fields are identical |
| `LAMSS_STATUS`, `LAMSS_CONTACT`, `VIEW_*` | field conversion: local x/y became longitude/latitude at the same field numbers, so the session datum is applied |
| `NodeStatus` in `NAV_DATA`, `IFS_DATA_IN`, `HYDROMAN_NAV_DATA` | field conversion from the old frontseat message |
| `ObjFuncRequest`, `ObjFuncResponse`, `ICEXOptimizerData` | field conversion: renumbered, now in `netsim.protobuf` |
| Map inputs (`goby.middleware.frontseat.protobuf.NodeStatus` on `node_status`, `map.Feature`) | generated from `NODE_REPORT`, `OLD_VIEW_*` and `VIEW_CIRCLE`, by the same code the gateway plugin uses, moved into a library |
| Contact ray on the map | generated from `CONTACT_REPORT` and navigation; it was not logged |
| Plain MOOS variables a kept MOOS app reads (`BEAM_DATA`, `BEARING_TRACKS`, `IFS_RAW_IN`, ...) | carried as a generic MOOS-variable message on `lamss::replay::moos`, named in the rule set's allow-list |
| Goby health and coroner messages | dropped |
| Raw modem payloads | not re-decoded: every DCCL id changed, and the decoded messages are logged beside them |

A rule set is data (YAML beside the protos of the toolbox that owns the messages), one per era: `2016-moos`, `2019-2020-hybrid`. The descriptor set of each era is built once from the `lamss` repositories' history and stored in the archive, so converting needs no old source tree. The unbuilt MOOS variable → Goby group catalogue of [05-middleware-moos-to-goby3](05-middleware-moos-to-goby3.md) is the same table read the other way; the rule sets and that catalogue are generated from one source.

### Older data

Decided 2026-12-04: the converter starts with the 2016 logs, because cruises older than 2016 will be wanted too, and they look like 2016, not like 2020: MOOS on both sides, no `.goby` file, protobuf carried as text in MOOS variables, and acomms messages of an older DCCL generation.

Adding an era needs three things and no code:

| Needed | From |
|---|---|
| A rule set: variable → today's type and group, field renames, the MOOS allow-list | Written against that era's logs; most of `2016-moos` carries over to its neighbours |
| The era's protobuf descriptor set, to parse `@PB[...]` values | The `lamss` repository's history at the date of the cruise. It starts in April 2011 and has message definitions from 2011 on (7 files at the end of 2011, about 30 from 2012). Earlier cruises need definitions from elsewhere, or rules written from the logged text |
| The session manifest: nodes, datum, time span | The `._moos` capture of each session; the datum changed four times during the 2016 test, so it is always per session |

What every MOOS-era log already has, whatever its age: `NODE_REPORT` for the map, `NAV_*` for the dense vehicle track, view markers, and the helm and mission-manager variables. A map replay of an older cruise therefore needs only the manifest and a short rule set; the descriptor set matters when an app is to be re-run on protobuf-valued inputs. Raw acoustic frames are never re-decoded: the decoded messages are logged beside them.

### Player: `goby_playback`, extended in Goby

Decided 2026-12-04: the player is not a lamss3 app. What replay needs beyond today's `goby_playback` is added to Goby first, in `GobySoft/goby3`, and lamss3 launches the stock tool. Nothing in the list below is specific to LAMSS, and every Goby user with a log gains it.

Today `goby_playback` paces entries by their time at `rate`, can start from an offset and filters by one group regex and by type. It republishes bytes unchanged, so times inside the messages stay in 2020; it has no end offset, pause, seek or loop; and it has no test. Added in Goby, in the order replay needs them:

| Addition to `goby_playback` | Needed for |
|---|---|
| A test: record with `goby_logger`, play back, compare | Everything after it; there is none today |
| Time shift: one offset added to every absolute time inside the messages. A time unit alone does not mark one (durations and timeouts have the same units), so the fields are those with the CF standard name `time` in the embedded descriptors, plus a configured list for messages without it; `goby log convert` already resolves both | R1: the tracker's 60 s limit, ages in Liaison |
| Group map: a recorded group is published on another group, or withheld | R1: the reference groups for re-run apps |
| Default exclusion of the requests every running app acts on (terminate, health, logger) | R1: a replay must not stop or query the apps it feeds |
| An entry that fails to read is skipped; today its partial bytes are published under the previous entry's group and type | R1: found in the survey |
| End offset, and pause, seek, step, loop and rate change on a control group; a status message (file, original time, rate, state) once a second | R2: watching a dive |
| A playback control in `goby_liaison` (play, pause, rate, a time slider and the original UTC time) | After R2 |

What stays in lamss3:

- The `replay` component, which writes the `goby_playback` configuration for each recorded node. A **profile** becomes a group map: `display` publishes everything recorded on its live group; `rerun:<apps>` maps the named apps' outputs to `lamss::replay::reference::<group>`.
- A small gateway plugin that posts the generic MOOS-variable messages to the MOOSDB of the subsystem they were recorded in. It is removed with the MOOSDB at M4.
- A configure-time check for the Goby version that carries these additions (`core/dependencies.yml` names no versions). lamss3 installs from the `continuous` channel, so each addition is usable as soon as it is merged.

Faster than real time is for watching. Parity runs use rate 1, or the offline harness below.

### Mission framework: a `replay` mode

`MODES` gains `replay`, and `by_mode` stops giving every non-`sim` mode the `run` entry (today a half-added mode would start the Micro-Modem and vehicle-computer components).

| In replay | Components |
|---|---|
| Kept | `interprocess` (gobyd, and MOOSDB + gateway until M4), `health`, `logging` (to a new instance directory), `viewer` with its Liaison plugins, `displays` |
| Added | `replay` (`goby_playback`, gateway plugin), one per recorded node |
| Kept on request (`--rerun`) | `icex_tracker`, `icex_optimizer`, the sonar chain from the bearing tracker on, `hydroman_client` and the `nav` subsystem |
| Absent | every `acomms` implementation, `mission_manager`, `ivp` and behaviors, frontseat drivers, `frontseat_sim`, `sensor_sim`, `icex_sim`, `net_sim`, `gps_sim`, `dvl_sim`, `durip`; the Liaison Commander is read-only |

A recorded session is described by a new concept, **`Recording`**: archive id, session id, the node logs it pairs, datum, time span and rule set. A cruise variant names one (`mbat test_2016`, `mbat sea_test_2019`, `icex20 untethered`, `icex20 fixed_h1`), and overrides what the session changes: datum, operation box, which buoy slot held the hydrohole modem, node names. `lm m replay` fetches the converted logs it needs, generates the instance and starts it under `supervisord` like any other mode.

Two code changes in apps make the re-runs possible:

- `lamss_icex_tracker` takes travel times from an in-process subscription fed by modem-driver threads it always starts. It gains a configuration in which it starts no drivers and subscribes to `icex_tracker_mm_rx` on interprocess. This is also the missing run-mode configuration: tracker, optimizer and `icex_sim` are `sim_only` today.
- `pICEXNav` applies a `TrackingResult` as a correction to the current HydroMAN solution. A 2020 correction was relative to the 2020 solution, so for open-loop replay the converter also emits the absolute fix (reported position plus correction).

### Parity

Two levels, the same comparison code.

1. **In the mission.** `lm m replay ... --rerun <apps>` runs the apps on recorded inputs and logs their output beside the reference groups. `lm m test` compares the two and writes a report (Markdown and plots) into the instance's log directory. On the map, the 2020 solution and today's are two tracks.
2. **Offline.** A ctest feeds the recorded inputs straight into the library (as `icex/src/test/trilateration` does with its 90 extracted fixes, now with the extraction scripted), with no clock or middleware in the way. This is the strict, deterministic check, and the one CI runs.

| Chain | Recorded inputs | Compared with | Sessions |
|---|---|---|---|
| ICEX tracker | `icex_tracker_mm_rx`, buoy `NODE_REPORT`, `TRANSMISSION_GRP_VEL`, `LAMSS_STATUS_IN` | recorded `TrackingResult`; the buoy's GPS in the fixed tests; the paper's medians | all six |
| ICEX optimizer | `objfunc_response`, selection requests, receptions | recorded selections and `optimizer_data`; packet success per layer | all six |
| Bearing tracker, track manager | `BEAM_DATA`, `BEAM_ANGLES`, `AEL_NAV`, `NAV_DATA`, `MISSION_STATE`, `LAMSS_DEPLOY_IN` | `BEARING_TRACKS`, `CONTACT_REPORT`, `BEARING_STAT` | MBAT 12 Dec 2019, 19:29 and 20:45 |
| Array element locator | `IFS_DATA_IN` | `AEL_NAV`, `AEL_X`, `AEL_Y` | 2016 (15,330 samples), 2019 |
| Navigation (HydroMAN 3) | `IFS_DATA_IN`, `IFS_RAW_IN`, tracker fixes | recorded `HYDROMAN_FUSED`, `HYDROMAN_VS_TRACKER`, GPS at surfacing | `20200311T184943`, `20200311T230306`; MBAT 12 Dec 2019, 16:47 |

The vehicles ran HydroMAN 1.x; lamss3 wraps HydroMAN 3. Navigation "parity" therefore means the error against the tracker and against GPS at surfacing is no worse, not that the numbers are equal (decided 2026-12-04; no HydroMAN 1.x build is made as a baseline). The paper's recipes are ported from Octave to Python in `icex/src/python` (decided: they may be public), so the figures can be regenerated from either the 2020 log or the re-run.

## Hosting the data

Decided 2026-12-04: a second public bucket, `lamss-cruise-data`, beside `lamss-virtual-ocean`, with the same access model (public read by bucket policy, no ACLs, anonymous HTTPS), separate because its contents are reviewed differently (scrubbed logs, not environment files) and grow per cruise. It is in us-east-1, not beside `lamss-virtual-ocean` in ap-southeast-2: it already existed there, empty, and was kept (decided 2026-12-06). Address: `https://lamss-cruise-data.s3.us-east-1.amazonaws.com/`.

```
<cruise>/                         2019-12-mbat-sea-test, 2020-03-icex20, 2016-02-icex16-mbat, ...
  manifest.yml                    sessions, nodes, datum, time spans; every file's size and SHA-256
  README.md                       what the cruise was, citation, licence, what was removed
  schema/descriptors.pb           the era's protobuf descriptor set
  raw/<node>/<session>/...        scrubbed originals (binary .goby copied unchanged), zstd, never rewritten
  reference/<node>/<session>/...  parity references: .h5, figure PDFs, HydroMAN and frontseat logs
  converted/<rules-version>/<session>/<node>.goby.zst
                                  derived; regenerated when the rules change
```

- **Two tiers.** `converted/` is what `lm m replay` downloads: tens of megabytes per session (a converted log is about the size of the `.goby`; all 99 topside `.goby` files of 2020 total 161 MB before compression). `raw/` is the reproducible source and is fetched only to convert or to look. Alogs compress about 14 times with zstd, `.goby` about 4.6 times.
- **What goes up.** For the 15 February 2016 pair: 476 MB of vehicle alog and 90 MB of topside alog, with their `._moos` and `._bhv` captures. For the six ICEX sessions: about 770 MB of topside files, 3.9 GB of vehicle and emulator sessions and 1.5 GB of HydroMAN and frontseat references, before compression. For the MBAT dives of 12 December 2019: about 630 MB. Left out: iBellhop and modem-network text logs (84 % of the topside text), plot PNGs, `.klog` caches, HydroMAN debug text, sonar `.sdf` files, truncated `.blog` temporaries, a duplicated directory and a boot image.
- **Fetching.** `core/src/python/lamss/mission/oceandata.py` becomes one module serving named stores (`virtual-ocean`, `cruise-data`), each with its cache directory and its `LAMSS_..._URL` override for a mirror or a local copy. It verifies SHA-256 against the manifest and decompresses on arrival. `lamss data list|fetch|verify` exposes it; `AGENTS.md`'s data-file rule gains the second bucket.
- **Publishing is a pipeline, not a copy**: `lamss data scrub <dir> <staging> --rules <toolbox>/cruise-data/<cruise>/scrub.yml` writes a new tree and its manifest; `lamss data verify` must find nothing; `lamss data publish` then uploads it. The originals stay offline. Built in [#137](https://github.com/GobySoft/lamss3/pull/137) (documented in `docs/tool/data.md`); `2016-02-icex16-mbat` was the first cruise uploaded (2026-12-06).

What the survey found that must not be uploaded (kinds only):

| Where | What | Action |
|---|---|---|
| Every topside `._moos`, every `iMOOS2SQL` text log (2016, 2019, 2020) | database host, user and password | blank the values |
| `._moos` files (2016, 2019) | a commented-out DCCL passphrase | blank the value |
| `icex_2020_topside_geov.sql` | a whole-server dump including the account table | do not upload; its positions are in the alogs |
| `._moos`, frontseat and acomms logs, `pNMEASender` logs | private IP addresses | replace with a placeholder |
| `*_latest.txt` links, Liaison logs, XCTD headers | account and directory names | drop the links; replace the names |
| Bluefin `misc/` logs, `vehicle.cfg`, an editor lock file | user names, a host name, addresses | drop |
| Cruise report, operator notes, a screenshot | people's names, an address in the picture | not uploaded (decided 2026-12-04) |

Only samples of the alogs were pattern-scanned, so `verify` runs over the whole upload set, with patterns (addresses, e-mail, home paths, key and password keywords) plus a local list of literal strings that must be absent. That list is never committed. The documentation site follows the same rule as the bucket: no passwords, keys, addresses, host names or e-mail addresses in any page.

**Future cruises** are replayable by construction if three things hold at sea: `goby_logger` logs every group (it does, and current logs carry entry times and descriptors), `lamss mission freeze` (planned in [06-missions-framework](06-missions-framework.md), not built) copies the generated configuration into the log directory, and the lamss3 commit is recorded there. `lamss data publish` then needs only the scrub.

## Steps

```mermaid
flowchart LR
  r0[R0 archive:<br/>scrub, bucket,<br/>lamss data] --> r1[R1 mechanism:<br/>replay mode, goby_playback,<br/>own-log round trip]
  r1 --> r2[R2 MBAT test 2016<br/>on the map:<br/>all-MOOS era]
  r2 --> r3[R3 MBAT 2019<br/>on the map]
  r3 --> r4[R4 sonar parity:<br/>2019, and the array<br/>locator on 2016]
  r3 --> r5[R5 ICEX20 paper<br/>sessions on the map]
  r5 --> r6[R6 ICEX20 tracker,<br/>optimizer, HydroMAN parity]
  r4 --> r7[R7 after M4:<br/>no MOOSDB]
  r6 --> r7
```

| Gate | Deliverable | Exit criterion |
|---|---|---|
| R0 | Scrub rules and report, `lamss-cruise-data` bucket, manifests, `lamss data` | The 15 February 2016 pair, the MBAT 2019 dives and the six ICEX sessions are in the bucket; `lamss data verify` passes on a fresh download; a scan of the upload set finds nothing |
| R1 | In Goby: `goby_playback` test, time shift, group map, default exclusions. In lamss3: `replay` mode, `Recording`, `replay` component, gateway plugin | The Goby additions are merged and in the `continuous` packages; `lm m sim example`, then `lm m replay` of the log it wrote, shows the same track on the map; a ctest asserts the replayed positions equal the recorded ones; no absent component starts |
| R2 | `lamss_log_convert` reading alogs, with the `2016-moos` rules and the 2016 descriptor set; `mbat test_2016` with `sikuliak` as the topside; in Goby, pause, seek, loop and status in `goby_playback` | The 15 February 2016 dive plays on both Liaison maps: the ship, the vehicle's dense track on its own map and its acoustic reports on the topside's, the deploy polygons and the 21 deploys with their mission states |
| R3 | The `2019-2020-hybrid` rules for alogs; `mbat sea_test_2019` | The 12 December 19:29 dive plays on both Liaison maps with its contacts, deploys and abort; the Display Center BTR shows the recorded bearing-time record |
| R4 | `--rerun` for the bearing tracker and track manager (2019) and the array element locator (2016, 2019); comparison and report | Bearing tracks, contact reports and element positions from today's apps are compared with the recorded ones, and the report is in CI for a five-minute excerpt |
| R5 | `.goby` version 2 input with timing from the text index; ICEX rules; `icex20` recordings | Each of the six sessions plays: buoys, camp, vehicle or stand-in buoy, tracker fixes and range circles, with the ICEX Liaison tabs live |
| R6 | Tracker replay input, optimizer re-run, offline harness, paper recipes in Python, HydroMAN 3 on recorded sensors | The table under "The paper's sessions" is regenerated from the re-run, and each number matches or its difference is explained in `icex/src/doc` |
| R7 | Rules regenerated for native Goby apps | With the MOOSDB gone, R2, R3 and R5 still pass from the same archive |

R1 needs no external data, so the mechanism is tested in CI from the first step. It is the one gate that waits on another repository: the Goby changes are small, separate pull requests, merged in the order of the table under "Player". R2 is the 2016 test because it is the plainest case and the one older cruises resemble: alogs only, so the converter's alog reader, the era rules, the per-session datum and renaming a node are all proven before any `.goby` input exists. It has no sonar data, so the first replay shows the map and the mission states and nothing on the Display Center's bearing-time record; that arrives at R3, with the mission lamss3 already has. R3 comes before R5 because the MBAT sea test needs neither ice nor the tracker.

## Changes to other chapters

| Chapter | Change |
|---|---|
| [00-overview](00-overview.md) | M5 in the document map, phases figure and dependency graph |
| [03-lamss-tool](03-lamss-tool.md) | `lamss data`, `lamss mission replay` |
| [04-dependencies-ci-packaging](04-dependencies-ci-packaging.md) | Minimum Goby version for `goby_playback`'s additions; `zstd` |
| [05-middleware-moos-to-goby3](05-middleware-moos-to-goby3.md) | The replay harness under "Testing the migration" is this chapter's offline level; the variable catalogue and the era rules share a source |
| [06-missions-framework](06-missions-framework.md) | `replay` mode, `by_mode`, `Recording`, `freeze` |
| [07-protobuf-split](07-protobuf-split.md) | "No wire compatibility with the old names" now has a consumer: the era rules |
| [09-toolboxes](09-toolboxes.md) | `core` (converter, `replay` component, gateway plugin, `lamss data`), `icex` (tracker replay input, recordings, recipes), `hydroman`, `mit` (`test_2016`, `sea_test_2019`) |
| [11-documentation](11-documentation.md) | `docs/missions/replay.md`, and a page per recording |

Found while reading, to correct in those chapters: [09-toolboxes](09-toolboxes.md) lists a buoy multiplexer among the native `icex` apps, and there is none in the tree (in 2020 it existed; the tracker's replay input replaces what it would feed); the status paragraph of [06-missions-framework](06-missions-framework.md) says `pLogger` is not built, and it is.

## Risks

| Risk | Mitigation |
|---|---|
| A credential or address reaches a public bucket | Scrub writes a new tree; `verify` gates the upload; literal-string list; the SQL dump is excluded outright |
| The text index does not pair with a `.goby` file for some session (checked on two of 99) | The converter fails loudly; the topside alog holds the same gateway traffic with times and is the fallback for everything but `icex_tracker_mm_rx` |
| Schema of February 2020 files differs from March | Rule sets are keyed by date range; only the March sessions are in scope |
| R1 waits on Goby changes being reviewed and packaged | Small pull requests in the order replay needs them; the `continuous` channel carries each one on merge; the converter and the archive (R0) do not depend on them |
| Time fields missed by the shift | The offline harness needs no shift; a test replays a lamss3 log and checks that no published time is older than the session start |
| HydroMAN 3 against HydroMAN 1.x is not a like-for-like comparison | Stated as "no worse against the tracker and GPS", not equality |
| Replay drifts out of date as apps migrate | Converted logs are regenerated from rules in CI; R1's round trip and R4's excerpt run on every change |

## Decisions

Made by the repository owner on 2026-12-04, from the eight questions this chapter first left open.

| Question | Decision |
|---|---|
| Where the cruise data lives | A second public bucket, `lamss-cruise-data`; not a prefix in `lamss-virtual-ocean`. Kept in us-east-1, where it already existed (2026-12-06) |
| How replay enters the mission framework | A third mode, `lm m replay`, with an allow-list of components; not cruise variants of `sim` |
| Which cruise first | The February 2016 MBAT test, then MBAT December 2019, then ICEX 2020 (changed later the same day from MBAT 2019 first: older cruises will be converted too, and they look like 2016) |
| Raw array recordings of December 2019 | They no longer exist. Sonar parity starts at the beam data; the beamformer is outside the parity chain |
| People's names (cruise report, operator notes, file headers) | Those files are left out of the bucket |
| The paper's figure recipes | Ported from Octave to Python in the public `icex` toolbox |
| Pause, seek and time shift | Added to `goby_playback` in Goby first; lamss3 has no player app of its own |
| Navigation parity | No worse against the tracker and against GPS at surfacing; no HydroMAN 1.x baseline build |
