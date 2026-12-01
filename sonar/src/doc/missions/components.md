# Mission components

*This page written by Claude*

`sonar` processes array data into bearings and tracks. Its components live in [`sonar/missions/component/`](../../../missions/component).

| Component | Processes | Requires |
|---|---|---|
| [`sonar`](../../../missions/component/sonar/sonar.py) (`passive`) | [pLamssAEL](../apps/pLamssAEL.md), [pLamssCBF](../apps/pLamssCBF.md), [pLamssBearingTracker](../apps/pLamssBearingTracker.md), [pGeoTracker](../apps/pGeoTracker.md), [pLamssTrackManager](../apps/pLamssTrackManager.md) | `interprocess`, `mission_manager` |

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
