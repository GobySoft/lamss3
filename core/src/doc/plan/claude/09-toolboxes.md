# Per-toolbox plans

*This document written by Claude*

What each toolbox contains at the end of Phase 3, what it needs from the old repos, and its specific risks. The item lists come from [01](01-source-inventory.md); this document is about order of work and design decisions inside each toolbox.

## core

**Contents**: `lamss` tool, CMake helpers, `lamss.core` protos and groups, `lamss.mission` Python package, the MOOS shim ([05](05-middleware-moos-to-goby3.md#cmoosapp-shim-population-b)), generic I/O apps, health glue, `henrik_util` math subset, `supun_util` coordinate helpers, newmat (thirdparty, transitional).

**Order of work**

```mermaid
flowchart LR
  a[CMake + tool] --> b[core protos + groups] --> c[gateway plugin] --> d[pCoroner -> health listener] --> e[pViewMessage] --> f[iSerialNMEA / iLineBasedComms] --> g[lamss.mission] --> h[MOOS shim]
```

**Decisions**

- `pCoroner` is not ported as an app. Its job (watch processes, publish a health summary) is done by a supervisord event listener in Python (`lamss_health_listener`) that publishes `lamss.core.ProcessHealth` through a tiny Goby3 publisher, plus `goby_coroner` for the Goby side.
- `pPBNodeReport`, `uTopsideSetup` and the `NODE_REPORT` string handling collapse into one `lamss_node_report` Goby3 app that converts between `openocean.Navigation`, Goby `NodeStatus`, and the `NODE_REPORT` string for pMarineViewer.
- `henrik_util` is split by a header-dependency walk: `CVectorUtils`, `CMeasAvg`, `CCovMat`, `CKalmanFilter` (rewritten without OpenCV), `Random` → `core`; `CAcousticModel`, `CRapRays`, `CEigenRays`, `CLamssNetcdf` → `virtual_ocean`; `CTarget`, `CTrack`, `CNoiseCovariance`, `Multistatic_SonarUtils` → `sonar`.
- GEOV is not supported (decided 2026-12-01): new map features in Liaison cover its use, so `iMOOS2SQL`, its feed, goes to the attic and nothing configures `goby_geov_interface`.

*This section written by Claude*

- The Goby3 gateway plugin is `core/src/lib/moos_gateway_plugin` (`liblamss_core_moos_gateway_plugin.so`, launched by `lamss_goby_moos_gateway`, which sets `GOBY_MOOS_GATEWAY_PLUGINS`). It keeps the acomms, `LAMSS_STATUS`, `NODE_REPORT`, view geometry and `HYDROMAN_HEALTH_IN` translations; the netsim performance and group-velocity translations go to a `virtual_ocean` gateway plugin and the ICEX ones to an `icex` plugin, so `core` needs neither netsim nor ICEX protos. Its config extension (`[lamss.core.goby_gateway_config]`, field 1000 of `GobyMOOSGatewayConfig`) is private to the plugin.
- Groups live in `lamss/core/groups.h` (namespace `lamss::core::groups`), installed with `lamss_core_protobuf`; the group names are unchanged so old and new processes interoperate.

**Tests**: proto build, DCCL ID uniqueness, group catalogue export, mission registry/render tests, shim round-trip test.

**Phase 1 status (MOOS apps)**

*This section written by Claude*

- `pViewMessage`, `pMOOSLink`, `iSerialNMEA` and `iLineBasedComms` are in `core/src/bin/` with their history and still MOOS apps. `lamss_add_app(... MOOS)` links Goby3's `goby_moos` (or only `MOOS::MOOS` with `NO_GOBY`); `lamss_find_moos()` and `lamss_find_ivp(<lib>...)` in `LamssToolbox.cmake` make the MOOS, Goby MOOS and MOOS-IvP targets available to other toolboxes.
- `henrik_util` so far holds only `CMeasAvg` (used by `iSerialNMEA`), in `lamss::core`; the rest of the core subset comes with its first consumer.
- `pViewMessage`'s ICEX 25 kHz destination switch (`ICEX_VEHICLE_TRANSMIT_SELECTION_IN`, `icex_25khz_id`) is removed from core and belongs to the `icex` toolbox.
- The apps' config protos are private to each app, in `package lamss.core`.

## autonomy

**Contents**: mission managers, mission script, track manager, frontseat drivers (Bluefin via Goby3 frontseat, hybrid, embedded), hybrid UUV control stack (SRToolbox), adaptive depth, tetra homing, environmental gradient, gateway/buoy node, mooring/vehicle simulators (`uSimArrayMooring`, `uMVS_Bluefin`, `uSimUnderseaVehicle_Vlamss`, `uSimMarine_DUTM`), IvP behaviors, `lamss.autonomy` protos.

**Order of work**: what M1 needs first (mission manager, Bluefin frontseat, `uMVS_Bluefin`, behaviors used by `mbat`), then the hybrid stack for the `hybrid` variant, then the rest.

**Decisions**

- **Behaviors** become one plugin library `lamss_autonomy_behaviors` with one directory per behavior, grouped by function (`depth/`, `survey/`, `tracking/`, `glider/`) instead of by author. Only the ~15 live LAMSS behaviors are ported in Phase 3; the SandShark and front-tracking families wait for a consumer. Each behavior gets a `bhv.j2` template in the mission framework.
- **No HydroMAN here.** Everything HydroMAN-related is in the `hydroman` wrapper toolbox below, so `autonomy` builds and runs without access to the HydroMAN repository.
- **`uSimMarine_DUTM`**: try to upstream dynamic-UTM to `uSimMarine` in MOOS-IvP; fall back to carrying the fork.
- **IvPico**: the mission manager's behavior-facing outputs are typed as `ivp.interface.Variable`/`Command` from the start ([05](05-middleware-moos-to-goby3.md#phelmivp-to-ivpico)).
- `pClusterPriority` (2008) and `pMissionMonitor` are attic unless the mission manager owner objects.

**Risks**: `uMVS_Bluefin` carries Bluefin-era source (license); `boost::statechart` is header-only and fine on 24.04 but the FSM code is the hardest to shim.

## hydroman

*This section written by Claude*

**Contents** (done): `cmake/LamssHydroMAN.cmake`, which clones HydroMAN at a pinned commit when the toolbox is built and installs its apps and libraries ([02](02-repository-layout-and-build.md#wrapper-toolboxes)); `iHydroMAN_LAMSS` (HydroMAN 3 and Bluefin only); the `lamss.hydroman` internal proto; the `hydroman` mission component (`iHydroMAN_Gateway`, `pHM_BasicModel`, `pHM_ModelCalibrator`, `pHM_LBLProcessor`, `pHM_DVLProcessor`, `pHM_SensorFusion`, `pHM_Manager`) and the `hydroman_client` component (`iHydroMAN_LAMSS`). Requires only `core`.

**Decisions**

- HydroMAN 3 only: no internal HydroMAN (1.x, the old `hydroman` flag's `pHydroMAN_*` apps, including `pHydroMAN_ICEXManager`) and no HydroMAN 2 configuration or protocol.
- The `pHM_*` set is the one LAMSS ran with HydroMAN 3 (DVL processor and the original sensor fusion, with HydroMAN 3's model coefficients); HydroMAN's newer velocity-sensor pipeline (`pHM3_VelProcessor`, `pHM3_SensorFusion`) is built but not configured, as `iHydroMAN_LAMSS` sends DVL messages.
- A vehicle's hydrodynamic model is its owner's data: the `hydroman` component takes it as `model` (pHM_BasicModel's `add_param_*` lines), and `mit` keeps Macrura's beside its platform class.
- `mit` uses `hydroman` optionally, by component name only; `hydroman` knows nothing of `mit` ([02](02-repository-layout-and-build.md#wrapper-toolboxes)).
- The `nav` subsystem runs HydroMAN's MOOS apps under supervisord with its own MOOSDB, as `hydroman_ext` did; this is the one subsystem allowed to keep MOOSDB after M4 ([05](05-middleware-moos-to-goby3.md)).
- Not ported: `iHydroMAN_PHINS` (unused with `hydroman_ext`: nothing reads its `PHINS_DATA`), the pymoos `nav_stub` (simulated track fixes; HydroMAN navigates without them), and the hybrid glider's actuators and modes in `iHydroMAN_LAMSS` (for the `hybrid` variant).

**Risks**: repository access for CI (`hydroman` is not built in lamss3 CI); version coupling between HydroMAN and `iHydroMAN_LAMSS`'s protobuf interface is tracked by the commit `LamssHydroMAN.cmake` pins.

## sonar

**Contents**: hardware drivers (`iDurip` + DM7820, `iMCC1608FS`), processing and tracking (CBF, AEL, bearing tracker, track manager, geo tracker, ping control, active chain), array geometry data, `lamss.sonar` protos. All sonar, array, noise and target simulators are in `virtual_ocean`.

**Order of work**: passive chain (M1 baseline uses it), then `iDurip` for runtime, then the active chain.

**Decisions**

- **DM7820 kernel driver**: packaged as `rtd-dm7820-dkms`, built in CI against the 24.04 HWE kernel headers. If RTD's license forbids redistribution, document the manual install and keep the module out of the tree.
- `pActiveSonarProcessor`, `pBearingTracker`, `pActiveRangeTracker`, `pActiveGeoTracker` are attic (superseded or OpenCV < 3).
- `uTDA` (FLTK viewer): attic. `sonar` drops FLTK from its dependencies; any sonar display that is kept moves to `gui` (check the passive chain for other FLTK users when porting).
- The processing chain is tested in CI against `virtual_ocean`'s simulators with a tiny array and a flat environment (the `smoke` variant).

## virtual_ocean

**Contents**: propagation and ocean models: NetCDF ocean models (SVP/CTD/ADCP), bathymetry and sound-speed services (NOAA, MSEAS, GDEM), netsim front ends (`uSimModemNetwork/Range/Signal`, `iNetSimManager`, the netsim processor plugin), sensor sims (CTD, GPS, DVL, PHINS, LBL, bathy), ship NMEA sim, beacon sim, the sonar and array simulators (`uSimPassiveSonar`, `uSimActiveSonar`, `uSimActiveContacts`, `uSimAEL`, `uSimTowedArray`, `uSimTargetBearings`, `uSimNoiseCovariance`, `uSimSelfNoise`, `uSimSourceArray`, `uSimTargets`, `uSimTrackDVL`), `henrik_util` acoustics subset, modem replicas and `lamss.virtual_ocean` protos, the Environment-side component base classes for the mission framework.

**Order of work**: `iNoaaBathy`, `uSimCTD`, `uSimGPS`, `uSimDVL`, `uSimPhinsINS`, `uSimPassiveSonar`, `uSimTowedArray`, `uSimNoiseCovariance`, `uSimTargets` (M1), netsim front ends (M2), ocean-model trio for the `hycom` variant (M2), active sonar sims, MSEAS/GDEM services (M3 ICEX20).

**Decisions**

- The environment data (890 MB in `missions-lamss/cruise/*/data`) moves to an AWS S3 bucket fetched on demand by `lm m` (`environment.data_url`, cached under `missions/data/cache`), with a 1 MB flat-bottom synthetic environment in-tree for tests.

  *This section written by Claude*

  The bucket is `s3://lamss-virtual-ocean` (`https://lamss-virtual-ocean.s3.ap-southeast-2.amazonaws.com/`), laid out `<ocean>/<region>/<source>/<file>`. Its contents on 2026-12-01:

  | Path | Size | For |
  |---|---|---|
  | `atlantic/mass_bay/hycom/mbat-box-dec2018-3days.nc`, `mbat-dec2018-3days-uv.nc` | 1.4 MB each | `mbat hycom` (sound speed, temperature and salinity; currents) |
  | `atlantic/mass_bay/gdem/0E4F81DCDFB60D9C18400D5B6FFC6808_ferret_listing.nc` | 2.4 MB | Mass Bay climatology (GDEM) |
  | `atlantic/jersey_shelf/mseas/MIT_sw06subsamAW_07may2013_geo_2006082800_2006082801_01h.nc` | 38 MB | `mab_sw06` (MSEAS) |
  | `global/hycom/hycom_glbv_930_2018073112_t180_ts3z.nc`, `..._uv3z.nc` | 2.4 GB each | global HYCOM (e.g. `irminger`) |
  | `pacific/ne_pacific/bathymetric/ETOP01_Bed_c_gmt4_nwpac.nc` | 13 MB | NE Pacific bathymetry |
  | `pacific/ne_pacific/hycom/GLBu008_expt91p1_2015_06_01.nc`, `hycom_glb_regp07_2020060100_t021.nc` | 61 MB, 128 MB | NE Pacific HYCOM |

  Fetching is not built yet, and comes before `hycom`: an environment names its files by bucket path, and `lm m generate` downloads each once into a cache outside the source tree (the global files are 2.4 GB), then gives templates the local path.
- `uSimCTD_OceanModel`, `uSimADCP_OceanModel` and `uSVP_OceanModel` are ported as three apps, as they are, sharing `CLamssNetcdf` (`lamss_virtual_ocean_henrik_util`); they are not merged (decided 2026-12-01).
- Bellhop runs come from netsim: its `acousticstoolbox` library (`environment.proto`, `svp_request_response.proto`, `iBellhop_messages.proto`) and the `iBellhop` app ship in `libnetsim-dev`/`netsim-apps`, and `netsim_core`/`netsim_manager`/`netsim_udp` provide the modem network. Only BELLHOP (2D) and `toasc` are carried from `thirdparty/at`, as `virtual_ocean/src/thirdparty/at`, because nothing packages `bellhop.exe` (decided 2026-12-01; the rest of the toolbox is not carried).
- lamss3's `lib_netsim_processor` is the *processor plugin* netsim needs to simulate propagation (netsim's own docs point at the old `github.mit.edu/lamss` repos for it). Once it lives in `virtual_ocean`, ask GobySoft to update netsim's documentation to point at lamss3.
- netsim links `libgoby_moos` and MOOS 10 for its `netsim_goby_moos_gateway` plugin, so removing MOOS from lamss3 (M4) does not by itself remove MOOS from a netsim host; that is a netsim decision.

**Risks**: NetCDF C++ API moved from `legacy` to `netcdf-cxx4`, affecting `CLamssNetcdf`; `uSimPassiveSonar` (4k lines) is the lab's most actively edited app, so port it early and in one piece to avoid merge pain with ongoing work in `lamss-shared`.

**Phase 2 status (M1 apps)**

*This section written by Claude*

- In `virtual_ocean/src/bin/` with their history, still MOOS apps: `iNoaaBathy`, `uSimCTD`, `uSimGPS` (from lamss); `uSimDVL`, `uSimPhinsINS`, `uSimPassiveSonar`, `uSimTowedArray`, `uSimNoiseCovariance`, `uSimTargets`, `uSimAcoBeaconRngBrg`, `uSimModemNetwork`, `iNetSimManager` (from lamss-shared). Config protos are private to each app, in `package lamss.virtual_ocean`.
- `CRapRays`, `CEigenRays` and `CLamssNetcdf` are `lamss_virtual_ocean_henrik_util` (`lamss::virtual_ocean`). `CAcousticModel` is not ported: no M1 app uses it, and it needs netsim. `CTarget` and `CNoiseCovariance`, which the split above gives to sonar, are in core's `henrik_util` with `CVectorUtils`, `Random`, `CCovMat`, `CBessel`, `str_num` and `parse_stat`, because the simulators need them and virtual_ocean requires only core.
- netsim is optional (packaged for jammy, noble and resolute since 1.3.0+5). Without it `uSimModemNetwork` and `iNetSimManager` are not built, `uSimPassiveSonar` refuses `ray_acoustics` and `svp_updates` (its Bellhop and SVP requests), and `iNoaaBathy` does not answer `BATHY_REQUEST`.
- `CLamssNetcdf` uses NetCDF's C API (`libnetcdf-dev`), so the C++ API change in the risk above does not apply. None of these apps needs newmat.

## gui

*This section written by Claude*

**Contents**: everything that needs a display library, so that Wt, FLTK, OpenGL and Bokeh are installed only where `gui` is activated (topside and developer machines, not vehicles or most CI jobs):

- Liaison plugins for lamss3: a `lamss.core` group viewer and `lamss_appcast_viewer` for the shim's AppCast group ([05](05-middleware-moos-to-goby3.md#cmoosapp-shim-population-b)).
- The `viewer` mission component: `goby_liaison`, pMarineViewer while it is still used, and configuration for `goby_opencpn_interface` (headless, from `goby3-apps` in `core`).

  *This section written by Claude*

  Liaison's map draws what GEOV drew for LAMSS (op box, x/y grid, next waypoint, helm polygons and seglists, view circles, contact bearing lines, tracks) when goby_liaison supports map features (goby3 3.8.0): the viewer configures the static overlays from the cruise, the gateway plugin turns `OLD_VIEW_*`, `VIEW_CIRCLE` and `MAP_FEATURE` into features, and the `view_point`, `view_polygon`, `view_seglist` and `lamss_contact` acomms messages bring the vehicles' drawings to the topside ([viewer](../../../../../gui/src/doc/missions/viewer.md#map-overlays)). MSEAS, CTD and CP overlays, active-sonar contacts and NaFCon are not covered.
- The LAMSS Display Center and its plot servers (`btr_plot`, `tloss_display`, `eeof_plot`, `small_uVis`, `tda_plot`, `lamssDC_server`), ported as they are, reading MOOS through pymoos; moving them to Goby3 groups is Phase 4 work (decided 2026-12-01).
- Any future desktop GUI (FLTK, Qt).

**Dependencies**: `goby3-gui`, `libgoby3-gui-dev` (Wt), `moos-ivp-gui` (pMarineViewer: FLTK + OpenGL), `python3-websockets`, pymoos and `lib_pylamss` for the Display Center (pymoos is not packaged for Ubuntu: a pip build against MOOS 10 or a lamss3 build), and Bokeh, which Ubuntu does not package and so comes from a pinned pip venv ([04](04-dependencies-ci-packaging.md#dependenciesyml-files)). `gui` requires only `core`.

**Order of work**: the viewer component (M1 topside, optional), Liaison plugins, then the Display Center and plot servers for the `displays` variant (M2).

**Decisions**

- Nothing outside `gui` may need a display library to build or run. A toolbox with a GUI part declares `OPTIONAL gui` and builds that part only when `gui` is active (icex's Liaison plugin), and a platform lists the viewer as an `optional` component, so missions generate and run without `gui` ([06](06-missions-framework.md#concepts)).
- pMarineViewer stays only until Liaison covers what operators use it for; then `moos-ivp-gui` leaves the dependency list.
- OpenCPN support is configuration of Goby3's existing `goby_opencpn_interface`, not new code.

**Risks**: the Display Center was written for Bokeh 2.2.3; whether that still installs on the Python of noble and resolute is unchecked, and a move to Bokeh 3 may be needed. Bokeh being pip-only is the one exception to apt-only dependencies ([04](04-dependencies-ci-packaging.md#dependenciesyml-files)).

## mit

**Contents**: cruises (`mbat`, `irminger`), fleets, platforms (`macrura`, `unicorn`, `resolution`), concrete environments, cruise-specific templates and data (DCCL acomms configs, modem ID lookup, op regions).

**Decisions**: in-tree, a regular directory of lamss3 rather than a submodule ([02](02-repository-layout-and-build.md#open-questions-for-the-human-plan)); no C++; CI runs `lm m generate` for every cruise and the smoke sim for `mbat`.

## icex

**Contents**: ICEX simulators, the three native Goby3 topside apps (tracker, optimizer, buoy multiplexer) and the Liaison plugin, the `icex20` cruise (M3), `hydrohole` mooring, `icex_sim` topside subsystem, `lamss.icex` protos, a vehicle app for the ICEX mission handlers that `pLamssMissionManager` no longer carries.

**Decisions** (2026-12-02, after a survey of the ICEX code):
- In-tree, like `mit`, and it requires `hydroman`; CI's `build-icex` job reads HydroMAN with a deploy key.
- M3 is simulation only: no Freewave, buoy modems, 25 kHz listen modem or CSAC hardware.
- The tracker's trilateration is rewritten in C++ (no Boost.Python, no OpenCV), checked against the ICEX20 topside logs.
- `TrackingResult` takes a two-byte DCCL ID (5128) and still fits the 64-byte Micro-Modem frame.
- `TrackingResult`'s ice drift keeps its 0.01 m/s precision, and the Liaison map keeps every fix from a transmission, attached to the vehicle, until its next slot (owner, 2026-12-03).
- Ice drift reaches HydroMAN 3 through a bridge, as needed, not an interface change.
- The 2020 ICEX handlers of `pLamssMissionManager` (camp tracking, moving op region and abort point, 10/25 kHz swap) come back as a separate icex app, not inside `autonomy`. Camp following (2026-12-03, by the owner) lives in `pICEXNav`, which posts the camp and its drift as a generic `OPERATION_REFERENCE`; `pLamssMissionManager` only moves its op region, abort point and deploy patterns with that point.
- `pNMEASender`, `uSimHydroholeNav`, `iICEXTracker`, `uSimICEXTracker` and the ICEX16 protos come over only if needed; the MATLAB `icex_eeof_lib` goes to attic unless used.
- The Liaison plugin needs `libgoby3-gui-dev` (Wt 4; 127 errors from the Wt 3 API), so it is built only when `gui` is active.

**Order of work**: (1) skeleton, protos and DCCL IDs, `uSimICEXMotion`; (2) gateway plugins and `uSimModemRange`; (3) buoy multiplexer, optimizer, tracker; (4) Beaufort environment, `icex20` cruise, camp, buoys and netsim extensions (a second `netsim_udp` at 25 kHz, buoy GPS); (5) vehicle side; (6) the HydroMAN bridge; (7) the Liaison tab; (8) an acceptance simulation. The `arctic` cruise is not ported (IRIS modem is dropped); it goes to attic.

**Status** (2026-12-03): steps 1–8 are done. Step 5's 25 kHz part followed: the hydrohole is on a 25 kHz netsim network of its own with Macrura's listen modem, and a `VehicleTransmitSelection` from the camp makes `pICEXNav` swap Macrura's pAcommsHandler drivers and MAC cycle ([icex20](../../../../../icex/src/doc/missions/icex20.md#transmitting-at-25-khz)); pViewMessage's 25 kHz destination switch is not ported, as `icex20` sends no view messages over acomms. The `icex20` simulation tracks Macrura from the four buoys to about 1 m, Macrura follows the camp, and in the acceptance run HydroMAN corrected by the tracking range stays within 15 m of the truth (median 1–2 m) under drifting ice, against about 50 m uncorrected, while the optimizer, in automatic mode, moves the transmitter between buoys ([icex20](../../../../../icex/src/doc/missions/icex20.md#acceptance)).

**Risks**: nobody has run ICEX code since 2021; HydroMAN 3 has no camp-drift input; `TrackingResult`'s frame budget; the HYCOM files cover only 1–3 March 2020.

*This section written by Claude*

**Replay** ([12-cruise-data-replay](12-cruise-data-replay.md)): the six ICEX 2020 topside sessions behind the UComms 2020 paper become `icex20` recordings. The tracker gains a configuration that starts no modem drivers and takes `icex_tracker_mm_rx` on interprocess (also its missing run-mode configuration), the paper's figure recipes are ported to Python here, and the converter lives in `core`; the player is `goby_playback`, extended in Goby. There is no buoy multiplexer in the tree; in replay the recorded receptions feed the tracker directly.

## attic

**Contents**: everything in [01](01-source-inventory.md#attic-submodule). Structure mirrors the toolbox layout so an item can be promoted by moving a directory. It is **never built**: there is no CMake entry point, no CI, and `lamss toolbox activate attic` is refused. Promoting something out of attic means moving it into a real toolbox and making it build there.

## Cross-toolbox: the group catalogue

Each toolbox owns the Goby groups for the messages it defines and publishes a `groups.h` plus a generated `groups.md` table (name, type, publisher apps, subscriber apps). The union is the lamss3 interface document and the input for the per-app README tables ([08](08-code-style-licensing-maintenance.md#documentation)). The first version is generated from the MOOS variable catalogue script in [05](05-middleware-moos-to-goby3.md#the-moos-variable--goby-group-catalogue).
