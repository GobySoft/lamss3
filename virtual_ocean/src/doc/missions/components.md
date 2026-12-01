# Mission components

*This page written by Claude*

`virtual_ocean` simulates the ocean and the vehicle's sensors in it. Its components run only in simulation (`sim_only`) and live in [`virtual_ocean/missions/component/`](../../../missions/component).

| Component | Processes | Placed by | Notes |
|---|---|---|---|
| [`bathymetry`](../../../missions/component/bathymetry/bathymetry.py) | [iNoaaBathy](../apps/iNoaaBathy.md) | an environment's `components` | reads `environment.data_dir`/`environment.bathymetry.file` (NetCDF); `publish_interval` (5 s) |
| [`gps_sim`](../../../missions/component/gps_sim/gps_sim.py) | [uSimGPS](../apps/uSimGPS.md) | a platform's simulation subsystem | fixes while shallower than `max_depth` (5 m), every `interval` (2 s), after `min_time` (15 s) at the surface |
| [`targets`](../../../missions/component/targets/targets.py) | [uSimTargets](../apps/uSimTargets.md) | a platform's simulation subsystem | starts the cruise's `target` (`x`, `y`, `depth`, `heading`, `speed`, `freq`, `bandwidth`, `spl`, `strength`, `tones`) as `auto_target`; more arrive as `TGT_STATE_IN` |
| [`ctd_ocean_model`](../../../missions/component/ctd_ocean_model/ctd_ocean_model.py) | [uSimCTD_OceanModel](../apps/uSimCTD_OceanModel.md) | an environment's `platform_components` (a platform's main subsystem) | see [ocean model](#ocean-model); `publish_interval` (1 s) |
| [`adcp_ocean_model`](../../../missions/component/adcp_ocean_model/adcp_ocean_model.py) | [uSimADCP_OceanModel](../apps/uSimADCP_OceanModel.md) | an environment's `platform_components` (a platform's main subsystem) | see [ocean model](#ocean-model); `publish_interval` (2 s), `altitudes` (1), `altitude_increment` (1 m), `minimum_altitude` (0 m) |
| [`bellhop`](../../../missions/component/bellhop/bellhop.py) | iBellhop (netsim-apps), which runs `bellhop.exe` and `toasc.exe` | a platform's simulation subsystem | see [below](#bellhop) |
| [`passive_sonar_sim`](../../../missions/component/passive_sonar_sim/passive_sonar_sim.py) | [uSimTowedArray](../apps/uSimTowedArray.md), [uSimNoiseCovariance](../apps/uSimNoiseCovariance.md), [uSimPassiveSonar](../apps/uSimPassiveSonar.md), `sonar_data_cleaner` | a platform's simulation subsystem | see below |

An environment lists the components it simulates and names the subsystem they join (`subsystem`). For example, the `mit` toolbox's `mass_bay` puts `bathymetry` in each platform's `frontseat_sim`.

## passive_sonar_sim

*This section written by Claude*

Simulates a towed array and the targets it hears. uSimTowedArray shapes the array behind the vehicle from `NAV_*`. uSimNoiseCovariance and uSimPassiveSonar write element time series into the subsystem's run directory, 3 MB a frame, and announce each file in `SONAR_FILENAME` for a beamformer (the `sonar` toolbox's `passive` component) to read. `sonar_data_cleaner` deletes files older than `keep_minutes` (2), so a long simulation does not fill the disk.

| Parameter | Default | Meaning |
|---|---|---|
| `bellhop` | `false` | arrivals from iBellhop (the [`bellhop`](#bellhop) component, in the same subsystem); otherwise analytic rays in the environment's linear profile (`environment.sound_speed`, `environment.bathymetry.depth`) |
| `keep_minutes` | 2 | age at which data files are deleted |
| `noise_level` | 40 | ambient noise (dB) |
| `elements`, `sampling_frequency`, `samples`, `array_type` | 32, 12000, 24000, `DURIP` | the array and its frames |
| `tow_point`, `spacing_groups` | DURIP | array geometry |

## Ocean model

*This section written by Claude*

`ctd_ocean_model` and `adcp_ocean_model` sample the environment's `ocean_model` at the vehicle's position (`NAV_DATA` from pLamssMissionManager), so they join the platform's main subsystem, through the environment's `platform_components`. `ocean_model` names the model's `kind` (`HYCOM`; the apps also read `GDEM`, `MSEAS`, `SIO` and `EEOF`) and its files in the `lamss-virtual-ocean` bucket, which the `ocean_data` template filter fetches into the cache: `ts_file` (temperature and salinity) for the CTD and `uv_file` (currents) for the ADCP. Both start at the model's first time step (`fixed_model_start_time`). The `mit` toolbox's `mass_bay` has a `hycom` variant with three days of HYCOM, which gives every AUV in it both components.

## bellhop

*This section written by Claude*

Runs netsim's iBellhop, which answers `BELLHOP_REQUEST`s (from uSimPassiveSonar with `bellhop` on) by running BELLHOP, the Acoustics Toolbox's ray tracer, and publishes `BELLHOP_RESPONSE`. Its background environment comes from the cruise's: the linear profile `environment.sound_speed` sampled `profile_samples` times down to `environment.bathymetry.depth`, over a half-space bottom; each request sets its own receivers, beams and frequency. It writes its BELLHOP files in the subsystem's run directory.

`bellhop.exe` and `toasc.exe` are built from [`virtual_ocean/src/thirdparty/at`](../../../src/thirdparty/at/README.md) when CMake finds a Fortran compiler (`gfortran`); iBellhop is in `netsim-apps`.

| Parameter | Default | Meaning |
|---|---|---|
| `frequency` | 1000 | background frequency (Hz); requests set their own |
| `profile_samples` | 11 | samples of the sound speed profile |
| `bottom` | `sound_speed` 1700, `shear_speed` 200, `density` 2.0, `attenuation_db_per_wavelength` 0.5 | the half-space bottom, from the old MBAT winter environment |
