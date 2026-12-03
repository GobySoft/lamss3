# Mission components

*This page written by Claude*

`virtual_ocean` simulates the ocean and the vehicle's sensors in it. Its components run only in simulation (`sim_only`) and live in [`virtual_ocean/missions/component/`](../../../missions/component).

| Component | Processes | Placed by | Notes |
|---|---|---|---|
| [`bathymetry`](../../../missions/component/bathymetry/bathymetry.py) | [iNoaaBathy](../apps/iNoaaBathy.md) | an environment's `components` | reads `environment.bathymetry.data`, a NetCDF file in the `lamss-virtual-ocean` bucket, or else `environment.data_dir`/`environment.bathymetry.file`; `publish_interval` (5 s) |
| [`gps_sim`](../../../missions/component/gps_sim/gps_sim.py) | [uSimGPS](../apps/uSimGPS.md) | a platform's simulation subsystem | fixes while shallower than `max_depth` (5 m), every `interval` (2 s), after `min_time` (15 s) at the surface |
| [`targets`](../../../missions/component/targets/targets.py) | [uSimTargets](../apps/uSimTargets.md) | a platform's simulation subsystem | starts the cruise's `target` (`x`, `y`, `depth`, `heading`, `speed`, `freq`, `bandwidth`, `spl`, `strength`, `tones`) as `auto_target`; more arrive as `TGT_STATE_IN` |
| [`ctd_ocean_model`](../../../missions/component/ctd_ocean_model/ctd_ocean_model.py) | [uSimCTD_OceanModel](../apps/uSimCTD_OceanModel.md) | an environment's `platform_components` (a platform's main subsystem) | see [ocean model](#ocean-model); `publish_interval` (1 s) |
| [`adcp_ocean_model`](../../../missions/component/adcp_ocean_model/adcp_ocean_model.py) | [uSimADCP_OceanModel](../apps/uSimADCP_OceanModel.md) | an environment's `platform_components` (a platform's main subsystem) | see [ocean model](#ocean-model); `publish_interval` (2 s), `altitudes` (1), `altitude_increment` (1 m), `minimum_altitude` (0 m) |
| [`svp_ocean_model`](../../../missions/component/svp_ocean_model/svp_ocean_model.py) | [uSVP_OceanModel](../apps/uSVP_OceanModel.md) | an environment's `subsystem_components`, with `bathymetry`, in the subsystems of its requesters | sound speed profiles along a path from the environment's `ocean_model`; turns on the SVP requests of `passive_sonar_sim` and `net_sim` in its subsystem; see [below](#svp_ocean_model) |
| [`bellhop`](../../../missions/component/bellhop/bellhop.py) | iBellhop (netsim-apps), which runs `bellhop.exe` and `toasc.exe` | a platform's simulation subsystem | see [below](#bellhop) |
| [`passive_sonar_sim`](../../../missions/component/passive_sonar_sim/passive_sonar_sim.py) | [uSimTowedArray](../apps/uSimTowedArray.md), [uSimNoiseCovariance](../apps/uSimNoiseCovariance.md), [uSimPassiveSonar](../apps/uSimPassiveSonar.md), `sonar_data_cleaner` | a platform's simulation subsystem | see below |
| [`net_sim`](../../../missions/component/net_sim/net_sim.py) | netsim_manager, netsim_udp, netsim_goby_moos_gateway (netsim-apps), [uSimModemNetwork](../apps/uSimModemNetwork.md), uTimerScript | one platform's simulation subsystem, with `bellhop` | the simulated acoustic network; see [below](#net_sim-and-acomms-netsim) |
| [`modem_range`](../../../missions/component/modem_range/modem_range.py) | [uSimModemRange](../apps/uSimModemRange.md) | with `net_sim` | group velocities from a vehicle to modem moorings, for a tracker; `mobile_nodes` and `modem_moorings` are platform or `acomms.network` names, passed on as modem IDs |
| [`acomms` (`netsim`)](../../../missions/component/acomms/netsim/netsim.py) | pAcommsHandler, [iNetSimManager](../apps/iNetSimManager.md) | each platform's `main`, in place of `udp` acomms | an implementation of core's [`acomms`](../../../../core/src/doc/missions/components.md#acomms) that sends through `net_sim`; resolving it in `run` mode is an error |

An environment lists the components it simulates and names the subsystem they join (`subsystem`). For example, the `mit` toolbox's `mass_bay` puts `bathymetry` in each platform's `frontseat_sim`. `subsystem_components` places others by subsystem name, as `irminger_sea` does with `svp_ocean_model`.

## passive_sonar_sim

*This section written by Claude*

Simulates a towed array and the targets it hears. uSimTowedArray shapes the array behind the vehicle from `NAV_*`. uSimNoiseCovariance and uSimPassiveSonar write element time series into the subsystem's run directory, 3 MB a frame, and announce each file in `SONAR_FILENAME` for a beamformer (the `sonar` toolbox's `passive` component) to read. `sonar_data_cleaner` deletes files older than `keep_minutes` (2), so a long simulation does not fill the disk. With [`svp_ocean_model`](#svp_ocean_model) in the same subsystem, uSimPassiveSonar asks it for sound speed profiles.

| Parameter | Default | Meaning |
|---|---|---|
| `bellhop` | `false` | arrivals from iBellhop (the [`bellhop`](#bellhop) component, in the same subsystem); otherwise analytic rays in the environment's linear profile (`environment.sound_speed`, `environment.bathymetry.depth`) |
| `keep_minutes` | 2 | age at which data files are deleted |
| `noise_level` | 40 | ambient noise (dB) |
| `elements`, `sampling_frequency`, `samples`, `array_type` | 32, 12000, 24000, `DURIP` | the array and its frames |
| `tow_point`, `spacing_groups` | DURIP | array geometry |

## Ocean model

*This section written by Claude*

`ctd_ocean_model` and `adcp_ocean_model` sample the environment's `ocean_model` at the vehicle's position (`NAV_DATA` from pLamssMissionManager), so they join the platform's main subsystem, through the environment's `platform_components`. `ocean_model` names the model's `kind` (`HYCOM`; the apps also read `GDEM`, `MSEAS`, `SIO` and `EEOF`) and its files in the `lamss-virtual-ocean` bucket, which the `ocean_data` template filter fetches into the cache: `ts_file` (temperature and salinity) for the CTD and `uv_file` (currents) for the ADCP. Both start at the model's first time step (`fixed_model_start_time`). The `mit` toolbox's `mass_bay` has a `hycom` variant with three days of HYCOM, which gives every AUV in it both components. [`svp_ocean_model`](#svp_ocean_model) reads `ocean_model` too, for whole profiles.

## svp_ocean_model

*This section written by Claude*

Runs uSVP_OceanModel, which answers an `SVP_REQUEST` (a source and a receiver) with one sound speed profile every `delta_range` along the path between them, down to the bottom there, in `SVP_RESPONSE`. It asks iNoaaBathy for the depths along the path (`BATHY_REQUEST`), so it requires `bathymetry` in the same subsystem. It answers only programs in its own MOOS community, so an environment lists both in its `subsystem_components` for the subsystems that ask: the `mit` toolbox's `irminger_sea` puts them in `sensor_sim` (uSimPassiveSonar) and `net_sim` (uSimModemNetwork), as missions-lamss ran them in the community of their requesters.

The model is the environment's `ocean_model`: `kind` picks it and the key of its file in the `lamss-virtual-ocean` bucket, which the `ocean_data` filter fetches.

| `kind` | File | Notes |
|---|---|---|
| `EEOF` | `eof_file` | an empirical EOF set: depths, a baseline profile, EOFs and their weights; `EOF_COEFFICIENTS` at start-up, new weights from `LAMSS_ENVIRONMENT_UPDATE_IN` |
| `HYCOM` | `ts_file` | the CTD's temperature and salinity file; configuration checked, not run in a mission |

uSVP_OceanModel also reads GDEM and MSEAS; `MODEL_FILES` in the component maps a kind to its file. Below the model's depths the profile follows `environment.sound_speed`, sampled `profile_samples` times down to `environment.bathymetry.depth` (the app uses only the first sample; see its [known issues](../apps/uSVP_OceanModel.md#known-issues-and-open-questions)).

| Parameter | Default | Meaning |
|---|---|---|
| `request` | `interval` 25 s, `range_resolution` 250 m, `depth_resolution` 20 m | what uSimPassiveSonar (`svp_update_interval`, ...) and uSimModemNetwork (`mseas_update_interval`, ...) in the same subsystem ask for; the values of missions-lamss' Irminger cruise |
| `profile_samples` | 11 | samples of the background profile |
| `depth_sampling` | every 2 m to 100 m, 10 m to 500 m, 50 m to 6000 m | `max_depth` and `sampling` (m) of each band, deepest last; replaces the request's `delta_depth` |
| `internal_wave` | `period` null (off) | `period` (s), `wavelength` (m), `heading` (deg) and `eofs` (`num`, `factor`): an internal wave modulating those EOFs' weights (`EEOF` only); missions-lamss' `internal_wave` flag used 200 s, 2000 m, 30°, EOF 1 × 2 and EOF 2 × 1, e.g. `--set 'platform.macrura.subsystem.sensor_sim.component.svp_ocean_model.internal_wave={period: 200, wavelength: 2000, heading: 30, eofs: [{num: 1, factor: 2}, {num: 2, factor: 1}]}'` |

Where a subsystem has `svp_ocean_model`, `passive_sonar_sim` turns on uSimPassiveSonar's `svp_updates` and `net_sim` uSimModemNetwork's `mseas_svp_updates`, with `request`'s values; elsewhere their configuration is unchanged. uSimPassiveSonar asks for the path from each simulated target to the array, and with `bellhop` on sends the profiles to iBellhop with its ray-trace requests (`water_column_action: OVERWRITE`). uSimModemNetwork asks for the path between each pair of modems and does the same.

In `lm m sim irminger bellhop` with a target posted as `TGT_STATE_IN` and the sonar on, uSimPassiveSonar asked every 25 s and each request was answered (10 ranges over 1.6 km); its `BELLHOP_REQUEST`s carried the EEOF profile (1509.4 m/s at the surface) and iBellhop answered them. In `lm m sim irminger netsim`, uSimModemNetwork on Pelagia sent 8 requests in two minutes, all answered, and 6 of its 8 `BELLHOP_REQUEST`s carried the EEOF profile; Macrura's status still reached Pelagia through netsim.

## bellhop

*This section written by Claude*

Runs netsim's iBellhop, which answers `BELLHOP_REQUEST`s (from uSimPassiveSonar with `bellhop` on) by running BELLHOP, the Acoustics Toolbox's ray tracer, and publishes `BELLHOP_RESPONSE`. Its background environment comes from the cruise's: the linear profile `environment.sound_speed` sampled `profile_samples` times down to `environment.bathymetry.depth`, over a half-space bottom; each request sets its own receivers, beams and frequency. It writes its BELLHOP files in the subsystem's run directory.

`bellhop.exe` and `toasc.exe` are built from [`virtual_ocean/src/thirdparty/at`](../../../src/thirdparty/at/README.md) when CMake finds a Fortran compiler (`gfortran`); iBellhop is in `netsim-apps`.

| Parameter | Default | Meaning |
|---|---|---|
| `frequency` | 1000 | background frequency (Hz); requests set their own |
| `profile_samples` | 11 | samples of the sound speed profile |
| `bottom` | `sound_speed` 1700, `shear_speed` 200, `density` 2.0, `attenuation_db_per_wavelength` 0.5 | the half-space bottom, from the old MBAT winter environment |

## net_sim and acomms netsim

*This paragraph written by Claude:* a component that drives modems for other nodes (icex's tracker, for the ice buoys) adds them to the network with `netsim_modems()`. When `net_sim` shares its subsystem with an `acomms` component, that one writes `modemidlookup.txt`, which then also lists the cruise's `acomms.network` modems.

*This section written by Claude*

Together they put acomms through netsim's software acoustic network instead of straight from one `pAcommsHandler` to another. `net_sim` runs in one platform's simulation subsystem (the `mit` toolbox's `mbat netsim` puts it in resolution's `net_sim`); every platform that talks through it lists the `netsim` implementation of `acomms` instead of `udp`.

```mermaid
flowchart LR
  subgraph vehicle [each platform, main]
    pah[pAcommsHandler<br/>DRIVER_UDP] 
    nr[IFS_DATA_IN or NODE_REPORT] --> ins[iNetSimManager]
  end
  subgraph ns [net_sim]
    udp[netsim_udp]
    mgr[netsim_manager]
    gw[netsim_goby_moos_gateway]
    usmn[uSimModemNetwork]
    bh[iBellhop]
  end
  pah -- "UDP, to netsim_udp port" --> udp
  udp -- "UDP, after the travel time" --> pah
  ins -- "TCP NavUpdate, netsim_manager port" --> mgr
  udp -- impulse_request --> mgr
  mgr -- "environment_nav_update,<br/>environment_impulse_request" --> gw
  gw -- "NETSIM_NAV_UPDATE, IMPULSE_REQUEST" --> usmn
  usmn -- "BELLHOP_REQUEST / RESPONSE" --> bh
  usmn -- IMPULSE_RESPONSE --> gw
  gw -- impulse_response --> udp
```

- **Packets:** each platform's `pAcommsHandler` sends every frame from its `acomms` port to the `netsim_udp` port. For each other modem (or only the destination, for an acknowledgement) netsim_udp asks for an impulse response; when it comes back with rays it holds the frame for the strongest ray's travel time and sends it to that modem's `acomms` port, unless the packet success method drops it. An impulse response without rays drops the frame.
- **Positions:** iNetSimManager sends the platform's position to netsim_manager over TCP: its frontseat's (`IFS_DATA_IN`), on a platform with a `frontseat` component, which in simulation is where the vehicle really is, or else its own `NODE_REPORT`. A vehicle navigating with HydroMAN reports HydroMAN's estimate in its `NODE_REPORT`, which would move the simulated acoustics with the estimate. netsim_manager passes it on as `NETSIM_NAV_UPDATE`, which uSimModemNetwork turns into a `NODE_REPORT` named after the modem. A platform that sets `position` (a ship holding station) runs no iNetSimManager: `net_sim`'s uTimerScript posts its `NODE_REPORT` every 5 s instead.
- **Propagation:** uSimModemNetwork keeps an eigenray table for each pair of modems, refreshed from the `bellhop` component's iBellhop, and answers each `IMPULSE_REQUEST` from it.
- **Names:** netsim calls a modem by its "modem TCP port", a port on netsim's audio server. netsim_udp opens no such port, so the platform's `modem_id` serves.
- **Environment id:** netsim_goby_moos_gateway takes its environment id from the last digit of its MOOSDB port, so `net_sim` gives netsim_manager the same one.

`net_sim`:

| Parameter | Default | Meaning |
|---|---|---|
| `ip` | `127.0.0.1` | where the platforms reach netsim_udp and netsim_manager |
| `packet_success` | `ALL_PACKETS_SUCCEED` | or `RANGE_TABLE`: a frame arrives with the probability interpolated in `range_table` at the range its travel time gives |
| `range_table` | `[]` | `range` (m) and `probability` pairs, at least two for `RANGE_TABLE` |
| `frequency`, `bandwidth` | 10000, 2000 | the modem's band (Hz), for the ray traces |
| `max_bounces` | 1 | the most boundary bounces a ray may have |
| `extent` | 1.0 | degrees around the cruise's datum inside which netsim_manager accepts positions |
| `networks` | `[]` | names of further networks, each relayed by a netsim_udp of its own (below) |

| Port | Use |
|---|---|
| `netsim_udp` | netsim_udp's UDP port |
| `netsim_manager` | netsim_manager's TCP port for iNetSimManager |
| `netsim_udp_<network>` | the UDP port of each further network's netsim_udp |

`acomms` (`netsim`):

| Parameter | Default | Meaning |
|---|---|---|
| `ip` | `127.0.0.1` | where netsim_udp reaches this platform's `acomms` port |
| `position` | `x`, `y`, `depth` null | a fixed position (local metres) for a platform without `node_report`; otherwise its `main` subsystem needs `node_report` |
| `station` | null | a cruise parameter with `x` and `y` (such as `gateway_buoy`) that sets `position`'s `x` and `y` |
| `listen` | `[]` | listen modems on `net_sim`'s further networks, each `network` and `modem_id` (below) |
| `swap_on_reset` | false | pAcommsHandler swaps its primary driver with the (single) listen modem on `ACOMMS_DRIVER_RESET` (`MOVE_LISTEN_DRIVER_TO_PRIMARY`) |

### Further networks

*This section written by Claude*

A modem hears only the modems on its own network, which is how two frequency bands are simulated (icex's [`icex20`](../../../../icex/src/doc/missions/icex20.md) has a 25 kHz network for the hydrohole and Macrura's second modem). Each name in `net_sim`'s `networks` gets a netsim_udp of its own, `netsim_udp_<network>`, with its own port; the modems without a network stay on the first, `netsim_udp`.

- **Joining one:** a `netsim` platform's `listen` adds a UDP listen driver to its pAcommsHandler, with its own `acomms_<network>` port, sending to that network's netsim_udp, and an iNetSimManager (`iNetSimManager_<network>`) for its position under that modem ID. A component's `netsim_modems()` puts a modem on a network with a `network` key.
- **Swapping:** with `swap_on_reset`, the listen modem also takes packets for the platform's own modem ID (an `aliases` entry in netsim_udp), since pAcommsHandler gives the listen driver that ID when it becomes the primary.
- **Shared propagation:** all networks share netsim_manager and uSimModemNetwork, at `frequency`. netsim_udp asks for every impulse response it sees and must know both modems of each, so a modem ID may be on one network only, and modem IDs are unique within a network; `net_sim` checks both.
- **A plug per network:** the extra netsim_udps and iNetSimManagers come from the same templates as the first, as core's [`Plug`](../../../../docs/missions/templates.md#one-template-several-programs).
