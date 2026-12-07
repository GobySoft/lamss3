---
marp: true
theme: lamss
paginate: true
size: 16:9
title: "LAMSS3: Overview"
footer: 'LAMSS3: Overview / Dec 2026'
---

<!-- _class: title -->
<!-- _paginate: false -->
<!-- _footer: "" -->

# LAMSS3: Overview

<p class="subtitle">LAMSS: Autonomous Marine Sensing Systems</p>
<p class="subtitle"><a href="https://lamss.dev">lamss.dev</a></p>
<p class="byline">GobySoft, LLC · 2026-12-07</p>

![logo w:300](../theme/gobysoft_logo.svg)

---

## What LAMSS3 is

- Version 3 of the MIT **Laboratory for Autonomous Marine Sensing Systems** (PI Prof Henrik Schmidt) software: apps, IvP behaviors, simulators and mission configuration for AUVs, moorings and topsides
- Built on 15+ years from the lab's work with extensive sea trials, converted (with substantial assistance from Claude AI) into an ongoing distributed open source project.
- One public repository, [GobySoft/lamss3](https://github.com/GobySoft/lamss3), replacing `lamss`, `lamss-shared`, `lamss-internal` and `missions-lamss`, with git submodules for external additions.
- Command line tool `lamss` (shorthand `lm`), e.g.,:

```sh
./init.sh                     # builds the lamss tool, sets up the shell, installs dependencies
lm tb activate icex           # lamss toolbox: icex and all it requires
lm dep install && lm b        # its packages; configure, build, install into build/usr
lm m sim icex20               # lamss mission: generate and start a cruise
lm data list                  # lamss data: the recorded cruise archive
lm docs serve                 # the documentation site (also served at https://lamss.dev)
```

---

<!-- _class: tight compact -->

## Toolboxes | `lm tb activate`

| Toolbox | Brings | Requires |
|---|---|---|
| **core** | `lamss` tool, mission engine, shared messages, Goby–MOOS gateway, replay | |
| **autonomy** | mission manager, IvP behaviors, frontseat interfaces | core |
| **sonar** | passive sonar: beamforming, bearing and track management | core, autonomy |
| **virtual_ocean** | vehicle, target, modem and sonar simulators; ocean models; netsim and Bellhop | core |
| **gui** | the `viewer` (goby_liaison or pMarineViewer) and the Display Center | core |
| **mit** | MIT's cruises and platforms: `mbat`, `irminger`, Macrura, Unicorn, Resolution | autonomy, virtual_ocean, sonar |
| **hydroman** | HydroMAN 3 model-aided navigation (private, optional) | core, autonomy |
| **icex** | the ICEX20 ice camp: tracker, optimizer, `pICEXNav`, log conversion rules | mit, hydroman, (gui) |

- Each toolbox is a CMake project with its own `missions/`, `src/doc/` and `dependencies.yml`
- A toolbox can either be part of the `lamss3` repo or its own submodule. Only `active` toolboxes are compiled or searched for missions, managing complexity.

---

## Missions: one class per concept

![fig w:1120](figs/mission-hierarchy.svg)

- **Inheritance** is the taxonomy (`Macrura` is a `Bluefin21`); **composition** assembles the mission (a fleet lists platforms, a platform lists components)
- One directory, one class: `icex/missions/platform/auv/macrura_ice/macrura_ice.py`; toolboxes extend each other's trees, merged into one `missions` package
- A **variant** is a named subclass in a file beside its concept. A single variant can optionally be given at launch time: `lm m sim icex20 <variant>`.

---

<!-- _class: tight -->

## Missions in code | `icex/missions/`

```python
class IcexCamp(Fleet):
    platforms = [SeaDragon, MacruraIce("macrura", topside="sea_dragon")]

class MacruraIce(Macrura):
    components = remove(replace(Macrura.components, UdpAcomms,
                                NetsimAcomms(listen=[{"network": "25khz", "modem_id": 14}], swap_on_reset=True)),
                        PassiveSonar) + [by_mode(sim=IcexNav(transmit_swap=True), run=IcexNav)]
    subsystems = remove(Macrura.subsystems, SENSOR_SIM)
    overrides = {"subsystem.main.component.mission_manager.follow_reference.enabled": True,
                 "subsystem.main.component.auv_behaviors.inverted_dvl": True, ...}

class SeaDragon(Topside):
    params = {"modem_id": 1}
    components = ... + [TrackerAcomms, IcexTracker(omit_hydrohole=False), IcexSim, IcexOptimizer(vehicle="macrura")]
    subsystems = Topside.subsystems + [Subsystem("net_sim", [..., NetSim(networks=["25khz"]), Bellhop, ...], mode="sim")]
    replay_components = replace(Topside.replay_components, Replay, Replay(time_fields=...)) + [optional("displays")]
```

- Lists are edited, not copied: `replace`, `remove`, `optional("<component name>")` (only if a toolbox defines it), `by_mode(sim=..., run=..., replay=...)`
- Each component renders Jinja plugs (`.moos`, `.bhv`, `.pb.cfg`) into one `supervisord` group per subsystem

---

<!-- _class: tight -->

## Parameters in layers | `lamss mission show --explain`

default → platform → fleet → cruise → **variant** → `.lamss/node.yml` → `--set`: every layer is kept, so any value can say where it came from.

```
$ lm m show icex20 untethered --explain datum
datum = {lat: 71.17733, lon: -142.40413}
  cruise    Cruise.params               datum.lat = 0.0                  lamss/mission/concept.py:307
  cruise    Cruise.params               datum.lon = 0.0                  lamss/mission/concept.py:307
  cruise    Icex20.params               datum.lat = 71.17911             icex/missions/cruise/icex20/icex20.py:18
  cruise    Icex20.params               datum.lon = -142.40474           icex/missions/cruise/icex20/icex20.py:18
  variant   Icex20Untethered.recording  datum.lat = 71.17733  <- wins    icex/missions/cruise/icex20/icex20_recordings.py:72
  variant   Icex20Untethered.recording  datum.lon = -142.40413  <- wins  icex/missions/cruise/icex20/icex20_recordings.py:72

$ lm m show icex20 hydroman --explain platform.macrura.subsystem.main.component.frontseat.publish_nav
platform.macrura.subsystem.main.component.frontseat.publish_nav = false
  default   BluefinFrontseat.params       publish_nav = true            autonomy/missions/component/frontseat/bluefin/bluefin.py:13
  variant   MacruraIceHydroMAN.overrides  publish_nav = false  <- wins  icex/missions/platform/auv/macrura_ice/macrura_ice_hydroman.py:27

$ lm m show icex20 --explain 'platform.*.modem_id'
platform.sea_dragon.modem_id = 1  <- platform  SeaDragon.params (icex/missions/platform/topside/sea_dragon/sea_dragon.py:39)
platform.macrura.modem_id = 4     <- platform  Macrura.params (mit/missions/platform/auv/propellor/bluefin21/macrura/macrura.py:12)
```

---

<!-- _class: tight -->

## Three modes, one CLI | `lamss mission`

| Mode | Runs |
|---|---|
| `sim` | every platform on this machine, with the environment and the `sim_only` simulators |
| `run` | one platform (`--platform`, or `.lamss/node.yml`) for a real deployment |
| `replay` | replay historic cruise data in today's LAMSS |

<div class="cols">
<div>

```sh
lm m list icex20
lm m sim icex20 hydroman --set warp=5
lm m run icex20 --platform macrura
lm m status
lm m tail -f pICEXNav
lm m stop
lm m visualize icex20 --depth subsystem
lm m test icex20
```

- Output: `build/<instance>/`, `run/`, and a `log/` directory per launch; one `supervisord` per instance

</div>
<div>

```
$ lm m list icex20
icex20 (icex, sim): fleet icex_camp,
                    environment beaufort_sea
  sea_dragon/main: interprocess, health,
    logging, view_message, viewer, acomms,
    icex_tracker, icex_sim, icex_optimizer
  sea_dragon/net_sim: interprocess, health,
    logging, net_sim, bellhop, modem_range,
    moos_link, bathymetry, svp_ocean_model
  macrura/main: interprocess, health, logging,
    view_message, node_report,
    mission_manager, ivp, frontseat, acomms,
    auv_behaviors, icex_nav, viewer
  macrura/frontseat_sim: interprocess, health,
    logging, frontseat_sim, gps_sim, bathymetry
```

</div>
</div>

---

<!-- _class: tight -->

## Mission tests | `lm m test`, `lamss_add_mission_test`

<div class="cols wide-left">
<div>

```yaml
# icex/missions/cruise/icex20/test/icex20.yml (excerpt)
test:
  name: icex20 cruise
  require_app:
    - { endpoint: sea_dragon_main, name: [gobyd, goby_logger,
        lamss_icex_tracker, lamss_icex_optimizer], timeout: 30 }
  run:
    - name: the tracker fixes macrura from three or more
            buoys and sends the correction
      expect:
        - endpoint: sea_dragon_main
          group: '^lamss::goby::pAcommsHandler_multiplex$'
          type: lamss.icex.TrackingResult
          condition: [{ field: dest, op: EQ, value: 4 },
                      { field: vehicle_pos.x_stdev, op: LT, value: 50 }]
          min_count: 3
          timeout: 240
```

</div>
<div>

- Declarative `goby test` files beside the cruise; endpoints are each subsystem's `gobyd`
- `lm m test` runs the actual test
- `lamss_add_mission_test(NAME ... CRUISE icex20 TEST ...)` registers it with ctest; Python checks then read the logs (fix error, camp following, HydroMAN)
- CI (CircleCI): format, docs, standalone toolbox builds, Ubuntu 22.04/24.04/26.04 on amd64 and arm64, and mission tests in parallel jobs

</div>
</div>

---

<!-- _class: tight -->

## ICEX20: the cruise

<div class="cols" style="grid-template-columns: 1fr 2.6fr; gap: 16px;">
<div>

- **Ice Camp Sea Dragon**, Beaufort Sea, March 2020
- **Macrura**, a Bluefin-21, under (potentially) drifting ice
- **Comms Buoys h1–h4**, and a **hydrohole** Micro-Modem, all at 10 kHz
- `sim`: netsim acoustic network, Bellhop, bathymetry, EEOF sound speed
- `run`: real system (reusing same classes as `sim`)

</div>
<div>

![fig w:850](figs/icex20-subsystems.svg)

<p class="credit"><code>lm m visualize icex20 --depth subsystem</code></p>

</div>
</div>

---

<!-- _class: tight -->

## ICEX20: the tracking range

- **`lamss_icex_tracker`** relays acomms through a buoy's modem, times Macrura's transmissions at every buoy, trilaterates, and sends a `TrackingResult` (64-byte Micro-Modem frame, DCCL 5128)
- **`lamss_icex_optimizer`** picks the transmitting buoy and receive depth from the virtual ocean's predicted performance
- **25 kHz network**: the camp can switch Macrura to its 25 kHz backup modem (only in the hydrohole)
- **`pICEXNav`** on Macrura: follows the drifting camp (op region and abort point move with it), and feeds fixes and the camp's drift to HydroMAN
- **Liaison**: the map's *ICEX ranges* and *ICEX fixes* layers, and the ICEXAcomms tab (queues, MAC cycle, driver, tracker modems)

| `icex20 hydroman`, ice drifting at 0.1 m/s | Corrected by the range | Uncorrected |
|---|---|---|
| HydroMAN's error under the ice | median 1–2 m | about 50 m after 8 min |

<p class="small">Acceptance tests <code>lamss_icex_mission_icex20_acceptance</code> and <code>_uncorrected</code>.</p>

---

<!-- _class: tight -->

## Real data: archive and conversion <span class="review">in progress</span>

```
$ lm data list
2015-12-icex16-lake-test      105 sessions  166.6 MB  ICEX16 lake test and simulations, December 2015
2016-02-icex16-mbat            51 sessions  203.4 MB  ICEX16 shakedown of the Bluefin-21 macrura, Massachusetts Bay, ...
2019-12-mbat-sea-test         154 sessions  554.0 MB  ICEX20 rehearsal with the Bluefin-21 macrura, Massachusetts Bay, ...
2020-03-icex20                143 sessions  940.8 MB  ICEX 2020 acoustic tracking and navigation of the Bluefin-21 ...

$ lm data convert 2020-03-icex20 20200311T230306 20200311T233013
lamss_log_convert: .../converted/20200311T230306/sea_dragon.goby: 918949 entries in, 119765 out
    (818236 dropped, 61761 renamed, 34735 converted), 0 failures
lamss_log_convert: .../converted/20200311T233013/macrura.goby: 16292275 entries in, 2241337 out
    (14064649 dropped, 0 renamed, 2227626 converted), 0 failures
```

- `lamss-cruise-data` AWS S3 bucket: logs, a `manifest.yml` with SHA-256s; `lm data fetch` caches them locally
- `lamss_log_convert`: 2020 `.goby` and `.alog` files to today's types and groups, by **per-era YAML rules** and converter plugins; from `2019-2020-hybrid`:

```yaml
- match: {scheme: PROTOBUF, type: LAMSS_STATUS}
  convert: icex_retype                       # copy by field name; local x/y to lat/lon with the session datum
  args: {type: lamss.core.LAMSS_STATUS}
```

---

<!-- _class: tight -->

## Recorded sessions are variants <span class="review">in progress</span>

```python
@variant("untethered")
class Icex20Untethered(Icex20):
    overrides = MICRO_MODEMS
    recording = session("20200311T230306", "2020-03-11T23:03:10+00:00", 15296.0, DATUM_11_MARCH,
                        "20200311T233013", "2020-03-11T23:30:12+00:00")    # Recording + RecordedNodes
```

```
$ lm m list icex20 untethered --mode replay
icex20 untethered (icex, replay): fleet icex_camp
  recording: 2020-03-icex20 20200311T230306, 2020-03-11T23:03:10+00:00, 255 min: sea_dragon -> sea_dragon, macrura -> macrura
  sea_dragon/main: interprocess, health, logging, view_message, viewer, replay, displays
  macrura/main: interprocess, health, logging, view_message, replay, viewer
```

```sh
lm m replay icex20 untethered                       # converts on first use, then plays each node's log
lm m replay icex20 untethered --rate 8 --start-from 1800
lm m replay icex20 untethered --rerun tracker,optimizer   # today's tracker on the 2020 receptions
lm m replay icex20 --from icex20 --check            # a simulation's own log, played back and compared
```

- Each node's log plays into its platform's `goby_playback`, aligned and time-shifted to now; the live system's gateways, Liaison and pViewMessage see it as it was
- `--rerun` moves the recorded outputs to `lamss::replay::reference::<group>`, so old and new sit side by side

---

<!-- _class: tight -->

## The untethered run, from the converted log

![fig h:440](figs/icex20-untethered-map.png)

<p class="small">Sea Dragon's log after <code>lm data convert</code>: buoys and camp from their GPS reports, Macrura from the statuses it sent over acomms, and the tracker's fixes (<code>figs/plot_session.py</code>).</p>

---

<!-- _class: tight -->

## The same run on Liaison, live <span class="review">in progress</span>

<div style="position: relative; height: 440px; margin-bottom: 16px;">
<img src="figs/icex20-untethered-liaison.png" style="position: absolute; left: 249px; top: 31px; width: 454px; height: 350px; box-sizing: border-box; border: 1px solid #b0b0b0;">
<div style="position: absolute; left: 722px; top: 24px; width: 430px; font-size: 19px; line-height: 1.35;">
<p style="margin: 0 0 10px 0;">Sea Dragon's own <code>goby_liaison</code>, as in a live mission, at the end of</p>
<pre style="margin: 0 0 12px 0;"><code>lm m replay icex20 untethered --rate 16</code></pre>
<ul style="margin: 0; padding-left: 1.1em;">
<li>Buoys, camp and Macrura from their recorded reports, with depths</li>
</ul>
</div>
</div>

---

<!-- _class: tight compact -->

## Next: Goby all the way down | Phase 4, milestone M4

| Today in lamss3 | Becomes |
|---|---|
| `GobyMOOSApp` apps: `pLamssMissionManager`, `uSimModemNetwork`, `pICEXNav`, … | native Goby3 apps; mechanical, as they already use protobuf |
| `CMOOSApp` apps: `pTetraHoming`, `uSimTowedArray`, … | rebuilt on a `CMOOSApp` shim over Goby3 |
| `pAcommsHandler`; `pHelmIvP` | `gobyd` intervehicle (configuration, not code); IvPico (next slide) |
| MOOSDB + `goby_moos_gateway` in every subsystem | gone, but for HydroMAN's `nav` subsystem until HydroMAN moves |

<div class="cols">
<div>

```cpp
subscribe("VAR", &App::handle);       // GobyMOOSApp
publish("VAR", msg);
interprocess().subscribe<groups::var>(  // Goby3
    [](const Msg& m) { ... });
interprocess().publish<groups::var>(msg);
```

</div>
<div>

- Mission tests and replays to avoid regressions

</div>
</div>

---

<!-- _class: tight -->

## Next: pHelmIvP → IvPico

<div class="cols wide-right">
<div>

- [IvPico](https://github.com/GobySoft/IvPico): the IvP helm for middlewares other than MOOS (initially Goby3 and ROS2).
- Its `ivp.proto` is the whole helm contract; nav and setpoints are `openocean.Navigation` and `ControlSetpoint`
- LAMSS behaviors (`BHV_OptAcoustDepth`, `BHV_GlideSlopeSpeed`, …) load as IvP plugins, unchanged
- IvPico uses standard MOOS-IvP with small patches to allow libraries to build independently of MOOS (upstream PR under review).

</div>
<div>

![fig w:620](figs/ivpico.svg)

</div>
</div>

---

<!-- _class: tight -->

## Next: more of the past, played back

<div class="cols">
<div>

**In the archive today** (`lm data list`)

| Cruise | Sessions | Era rules | Replayable |
|---|---|---|---|
| 2015-12 ICEX16 lake test | 105 | `2016-moos` | not yet |
| 2016-02 ICEX16 MBAT | 51 | `2016-moos` | not yet |
| 2019-12 MBAT sea test | 154 | `2019-2020-hybrid` | not yet |
| 2020-03 ICEX20 | 143 | `2019-2020-hybrid` | six sessions |

</div>
<div>

**Steps**

- **All-MOOS era:** `2016-moos` keeps only Goby traffic today; add rules that turn 2016 `.alog` variables into today's types, as `2019-2020-hybrid` does
- **Recordings as variants** for MBAT 2016 and 2019 (`mit` cruises), as `icex20_recordings.py` does for ICEX20
- **Older cruises:** the same `lm data scrub → verify → publish` path, one era's rules each
- **Replay controls:** pause, seek and status in `goby_playback` (to be built)

</div>
</div>

<p class="small">Each new cruise is a regression test: replay it after every change and compare.</p>
