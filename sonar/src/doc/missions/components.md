# Mission components

*This page written by Claude*

`sonar` processes array data into bearings and tracks. Its components live in [`sonar/missions/component/`](../../../missions/component).

| Component | Processes | Requires |
|---|---|---|
| [`sonar`](../../../missions/component/sonar/sonar.py) (`passive`) | [pLamssAEL](../apps/pLamssAEL.md), [pLamssCBF](../apps/pLamssCBF.md), [pLamssBearingTracker](../apps/pLamssBearingTracker.md), [pGeoTracker](../apps/pGeoTracker.md), [pLamssTrackManager](../apps/pLamssTrackManager.md) | `interprocess`, `mission_manager` |
| [`durip`](../../../missions/component/durip/durip.py) (run time only) | [iDurip](../apps/iDurip.md) | `interprocess` |

```mermaid
flowchart LR
  mm[pLamssMissionManager] -- NAV_DATA --> ael[pLamssAEL]
  file[SONAR_FILENAME] --> cbf[pLamssCBF]
  ael -- AEL_PITCH --> cbf
  cbf -- BEAM_DATA --> bt[pLamssBearingTracker]
  ael -- AEL_NAV --> bt
  bt -- bearings --> geo[pGeoTracker] -- TRACK_STAT --> tm[pLamssTrackManager]
  bt -- BEARING_STAT --> tm
  tm -- TRACK_REPORT --> acomms[acomms: lamss_track]
```

The chain runs while `SONAR_CONTROL` and `SONAR_PROCESS` are `ON`, which a `LAMSS_DEPLOY` with `Sonar_Control: SONAR_CONTROL_ON` and `Sonar_Process: SONAR_PROCESS_ON` sets. The defaults are the DURIP towed array on macrura from `missions-lamss`: 31 elements in three spacing groups, 47 beams, broadband processing around 800 Hz (`center_frequency`, `bandwidth`, `frequency_bins`), and the array centre 38.8 m behind the vehicle (`array_center_offset`).

While towing, the vehicle may not turn faster than the array allows: `passive` adds the [`bhv_array_safety`](../../../missions/component/sonar/passive/bhv_array_safety.bhv.j2) behaviour (`BHV_MemoryTurnLimit`, 45° in 30 s) to the subsystem's behaviour file as a `.bhv` [plug](../../../../docs/missions/templates.md#plugs).

The `mit` toolbox's [`lamss_track`](../../../../mit/src/doc/missions/mbat.md#acomms-messages) acomms message carries `TRACK_REPORT` to the topside.

*This section written by Claude*

`sonar`'s [`lamss_contact`](../../../missions/component/acomms/messages/lamss_contact.pb.cfg.j2) acomms message carries pLamssTrackManager's `CONTACT_REPORT` (an absolute bearing), with the vehicle's `NAV_*`, as DCCL `lamss.sonar.LAMSS_CONTACT`. Where it is received it posts `LAMSS_CONTACT_IN`, `CONTACT_REPORT_IN` (with the vehicle's x/y), a pMarineViewer `BEARING_LINE` (500 m, 180 s) and `MAP_FEATURE`: a 500 m ray from the vehicle's reported position along the bearing, `<vehicle>_contact_<track>` in goby_liaison's Contacts layer for 180 s, which the gateway plugin publishes. It queues for 180 s, just below `lamss_status`.

## durip

*This section written by Claude*

`durip` records the DURIP towed array on the vehicle with [iDurip](../apps/iDurip.md). It is `run_only`: it exists in `lm m run` and never in simulation, where virtual_ocean's `passive_sonar_sim` writes the array files instead. Like the simulator, it announces each file in `SONAR_DIR`, `SONAR_FILE_NUM` and `SONAR_FILENAME`, so `passive` runs unchanged on top of it.

| Parameter | Default | Meaning |
|---|---|---|
| `data_directory` | `null` (the subsystem's run directory) | where each run's `DURIP_<UTC time>` directory of files goes |
| `file_seconds` | 2 | length of each file |
| `gain` | `GAIN_0DB` | array gain (`GAIN_0DB`, `GAIN_6DB`, `GAIN_12DB`, `GAIN_18DB`) |
| `inline_array_offset` | -38.8 | array centre from the vehicle along the heading, m (negative is astern) |
| `nas_averaging_window` | 1 | compass samples in the running medians |
| `ael_prefix` | `DURIP_AEL` | prefix of the compass-based `_NAV`, `_HEADING`, `_PITCH`, `_X`, `_Y` |
| `calibration` | all 0 | `hdg_fore_offset`, `hdg_aft_offset`, `pitch_fore_offset`, `pitch_aft_offset`, degrees |

The array's compasses give a second estimate of where the array is. With the default `ael_prefix` it goes to `DURIP_AEL_*`, beside pLamssAEL's `AEL_*`, which still drive the chain; setting `ael_prefix: AEL` makes the compasses drive it, and then the platform should drop pLamssAEL so that the two do not both publish `AEL_NAV`.

iDurip is built only where RTD's DM7820 library is installed (see [lib_durip](../libraries/durip.md#installing-the-dm7820-library)). The mit Bluefin 21 platform adds the component at run time:

```python
class Bluefin21(Propellor):
    run_components = Propellor.run_components + [Durip]
```

Another platform with the array does the same, with overrides as for any component, e.g. `Durip(data_directory="/data/durip", gain="GAIN_12DB")`.
