# hydroman

*This section written by Claude*

The `hydroman` toolbox connects lamss3 to HydroMAN 3, the hydrodynamic model-aided navigation engine. HydroMAN is in a private repository, so lamss3 builds and runs without it: the toolbox is inactive by default, nothing outside `hydroman/` imports, links or includes from it except a toolbox that itself requires `hydroman` (`icex`), so is inactive without it too (`lamss_core_mission_optional_toolboxes` checks this), and other toolboxes use it only by component name, as `mit`'s `mbat hydroman` variant does. It requires `core` and `autonomy`, whose hybrid UUV proto carries the actuator data it forwards.

## Building

```sh
lamss toolbox activate hydroman
lamss build
```

The build clones HydroMAN at a pinned commit, builds it with its own CMake under `build/hydroman/upstream`, and installs its applications and libraries into `build/usr`. These CMake cache variables control the clone:

| Variable | Default | Meaning |
|---|---|---|
| `LAMSS_HYDROMAN_REPOSITORY` | `https://github.com/GobySoft/hydroman.git` | Repository to clone: a URL, or the path of a local clone |
| `LAMSS_HYDROMAN_REF` | empty: the pinned commit | Branch, tag or commit to build |
| `LAMSS_HYDROMAN_UPDATE` | `OFF` | Fetch `LAMSS_HYDROMAN_REF` again at every build, to follow a branch |

Configuring prints the repository and ref it will build. The build needs read access to the repository, and the pinned commit must be in it. Values given with `-D` stay in `build/CMakeCache.txt` until changed:

```sh
# the MIT repository, over SSH
lamss build -D LAMSS_HYDROMAN_REPOSITORY=git@github.com:HydroMAN-MIT/HydroMAN.git
# a branch of it, following new commits
lamss build -D LAMSS_HYDROMAN_REF=my-branch -D LAMSS_HYDROMAN_UPDATE=ON
# a clone you already have
lamss build -D LAMSS_HYDROMAN_REPOSITORY=$HOME/hydroman
# back to the pinned commit
lamss build -D LAMSS_HYDROMAN_REF= -D LAMSS_HYDROMAN_UPDATE=OFF
```

Without `LAMSS_HYDROMAN_UPDATE`, a branch is fetched once, when first checked out; changing `LAMSS_HYDROMAN_REF` or `LAMSS_HYDROMAN_REPOSITORY` checks out again.

## Contents

| | |
|---|---|
| [`iHydroMAN_LAMSS`](apps/iHydroMAN_LAMSS.md) | The vehicle's side: Bluefin or hybrid UUV frontseat data to HydroMAN, HydroMAN's solution as `HYDROMAN_NAV_DATA` |
| `lamss.hydroman` protos | `HydromanInternal`, whose `track_update` carries external position fixes |
| `hydroman` component | `iHydroMAN_Gateway` and the `pHM_*` apps, in a subsystem with its own MOOSDB; the platform gives its hydrodynamic model as `model` |
| `hydroman_client` component | `iHydroMAN_LAMSS`, connected to the platform's `hydroman` subsystem; for a hybrid UUV, `hybrid_actuators` (`<id>:<rpm\|angle\|mass>[:<mode id>], ...`) and the `propelled_mode_id` and `glider_mode_id` its model is keyed by |

Only HydroMAN 3 is configured. The `pHM_*` set is the one LAMSS ran with HydroMAN 3 (DVL processor and the original sensor fusion); HydroMAN's newer velocity-sensor pipeline (`pHM3_VelProcessor`, `pHM3_SensorFusion`) is built but not configured.
