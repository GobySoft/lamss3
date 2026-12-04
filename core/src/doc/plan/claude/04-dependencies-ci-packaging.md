# Dependencies, CI and packaging

*This document written by Claude*

## Target platforms

| Platform | Role |
|---|---|
| Ubuntu 24.04 (noble), amd64 and arm64 | Primary: developer machines, topside, vehicle payload computers (Jetson, PC/104 replacements), CI |
| Ubuntu 22.04 (jammy), amd64 and arm64 | Supported until its end of life (fielded vehicle computers) |
| Ubuntu 26.04 (resolute), amd64 and arm64 | Supported; Goby3 3.5+ already supports it |

Every Ubuntu LTS is supported until its end of life. CMake range `3.22...4.2` is set by 22.04's CMake.

## Dependency sources

```mermaid
flowchart LR
  apt[Ubuntu archive<br/>boost, protobuf, gsl, netcdf, hdf5, armadillo, fltk, pcap, python3-*] --> lamss3
  goby[packages.gobysoft.org<br/>goby3, dccl4, netsim, acousticstoolbox, moos10, moos-ivp] --> lamss3
  src[Source builds<br/>IvPico, HydroMAN 3 (fetched by its toolbox), DM7820 kernel module] --> lamss3
```

The old `DEPENDENCIES` Makefile pulled MOOS and MOOS-IvP from `ppa:tes/lamss-moos10` and `packages.gobysoft.org`. netsim 1.3.0's CI confirms that `libnetsim-dev`/`netsim-apps` and their Goby3/DCCL dependencies are built for noble. netsim also `find_package(MOOS 10)`s, so `libmoos10-dev` for noble exists on the same repository. `libmoos-ivp-dev`/`moos-ivp-apps` for noble exist on the same repository.

lamss3 installs from the `continuous/` channel of `packages.gobysoft.org` (decided): it tracks Goby3's development closely and needs features before they are released (`goby test`, used by the mission tests).

## `dependencies.yml` files

Format defined in [03](03-lamss-tool.md#lamss-dependencies-listinstall--lm-dep). Expected apt contents, derived from the old `DEPENDENCIES` and the survey ([01](01-source-inventory.md#dependencies-to-carry-forward)):

| Toolbox | apt packages | Source |
|---|---|---|
| core | `build-essential cmake ninja-build git libgoby3-dev libgoby3-moos-dev goby3-apps goby3-moos libdccl5-dev dccl5-compiler libprotobuf-dev protobuf-compiler libboost-all-dev libmoos10-dev moosdb10 moos10-essential libmoos-ivp-dev moos-ivp-apps nlohmann-json3-dev libnetcdf-dev libnetcdf-c++4-dev libgsl-dev python3-jinja2 python3-yaml supervisor` | — |
| autonomy | `libnetsim-dev` | — |
| hydroman | the Boost libraries and `libb64-dev` HydroMAN's own build needs | HydroMAN 3, fetched when built |
| sonar | `libgsl-dev libhdf5-dev libhidapi-dev libusb-1.0-0-dev libnetsim-dev` | DM7820 DKMS |
| virtual_ocean | `libnetsim-dev netsim-apps acousticstoolbox libnetcdf-dev python3-netcdf4` | — |
| gui | `goby3-gui libgoby3-gui-dev moos-ivp-gui python3-websockets` (`libgoby3-gui-dev` pulls in `libwt4-dev`; `moos-ivp-gui` pulls in FLTK and OpenGL) | Bokeh: not packaged by Ubuntu (jammy, noble), so pinned in the `--python-venv` venv |
| icex | `libnetsim-dev` (its Liaison plugin's `libgoby3-gui-dev` comes from `gui`) | — |
| mit | `python3-pandas python3-numpy python3-scipy` | — |

Notes:

- `gui` exists to keep the display stack (Wt, FLTK, OpenGL, Bokeh) off machines that do not need it: `core` no longer lists `goby3-gui`, `python3-bokeh` or `python3-websockets`, and `sonar` no longer lists FLTK (its FLTK viewer `uTDA` is attic; any other sonar display moves to `gui`). The OpenCPN interface (`goby_opencpn_interface`) is headless and comes with `goby3-apps` in `core`.
- Python packages come from apt only. The old `pip install -U bokeh websockets pymoos ...` is replaced; `pymoos` is not needed once the mission framework does not talk MOOS. Where a tool genuinely needs a pip package it runs in a venv created by `lamss dependencies install --python-venv`.
- `apt-key adv` is dead on 24.04; the GobySoft repo is added with a keyring file under `/etc/apt/keyrings/` and a `signed-by=` sources entry.
- `DEBIAN_FRONTEND=noninteractive` and `--no-install-recommends` for CI.

## CI

CircleCI, copying the pattern of [netsim](https://github.com/GobySoft/netsim)'s `.circleci/config.yml`: it already builds Debian packages for jammy, noble and bookworm on amd64, arm64 and armhf inside the `gobysoft/goby3-ubuntu-build-base:24.04.2` images and uploads to `packages.gobysoft.org` (`continuous/` for untagged builds, `release/` for tags). Reusing those images and that upload path means lamss3 packages land next to goby3, dccl and netsim with no new infrastructure. GitHub Actions would work equally well but would need the images and upload step recreated.

```mermaid
flowchart LR
  push[push / PR] --> fmt[clang-format check]
  push --> matrix
  subgraph matrix [build matrix: jammy, noble, resolute × amd64, arm64]
    each[each toolbox standalone<br/>find_package of installed upstream toolboxes]
    all[all in-tree toolboxes together]
  end
  matrix --> test[ctest + mission smoke sim]
  test --> pkg[debian packages: every 3.y push + tags]
  pkg --> apt[GobySoft apt repo or GitHub releases]
```

Branches: `3.y` is the main development branch (e.g. `3.0`, then `3.1`). Every push to `3.y` builds packages into the `continuous/` channel; tags `3.y.z` build into `release/`.

Jobs:

| Job | Does |
|---|---|
| `format` | `clang-format-18 --dry-run --Werror` over every tracked C++ and `.proto` file |
| `build-<tb>-standalone` | Container with deps from `core` and `<tb>/dependencies.yml` only; builds and installs the required toolboxes into `build/usr` (their `.deb`s once Phase 5 packages exist), then `cmake -S <tb>`; proves the toolbox is self-contained. noble amd64 only: distro and architecture coverage comes from `build-all` |
| `build-all` | From a stock `ubuntu:<codename>` image: `./init.sh`, `lm dep install && lm b --test` with every in-tree toolbox active, over jammy, noble, resolute × amd64, arm64 |
| `mission-smoke` | `lm m sim mbat --variant smoke --execute` for 5 simulated minutes under `warp`; asserts supervisord shows all processes `RUNNING` and the mission manager reached `DEPLOY` |
| `package` | `cpack -G DEB` per toolbox; `lintian` |
| `docs` | `lamss docs build --strict` (mkdocs-material, [11](11-documentation.md)) and `docs-check` (inferred pages' interface tables match the code); publishes to GitHub Pages from `main` |

Submodule toolboxes (`attic`) run their own CI in their own repositories, triggered on `lamss3` tags, and are **not** part of the `lamss3` required checks. `attic` is never built in CI (or anywhere by default). The `hydroman` wrapper is not built in `lamss3` CI at all: it depends on a private repository, and its own CI lives with that repository. `icex` requires `hydroman`; the `build-icex` job builds both, HydroMAN included, with a read-only deploy key on the HydroMAN repository, and skips pull requests from forks.

Containers: CI starts from stock `ubuntu:<codename>` images, so every run proves `init.sh` on a clean system; a prebuilt image is an optimisation for when dependency installation dominates the run time. The `gobysoft/goby3-ubuntu-build-*` images already carry Goby3's build dependencies; lamss3 could add a thin layer per distro (`gobysoft/lamss3-build-base:<codename>`) that installs `core/dependencies.yml`, rebuilt weekly so dependency drift shows up in the image build and not in every PR. netsim's CI still uses `apt-key adv`; lamss3 should use the keyring/`signed-by` form and offer that change back to netsim.

## Debian packaging (Phase 5)

- One source package per toolbox, `lamss3-<tb>`, producing `lamss3-<tb>` (apps + data), `liblamss3-<tb>-dev` (headers, CMake config, proto files) and `python3-lamss3-<tb>` where applicable.
- Generated with `cpack` from the same `install()` rules that fill `build/usr`, so packaging cannot drift from the developer build.
- `lamss3-core` ships the `lamss` tool and `init.sh` is unnecessary on packaged systems.
- Kernel module for DURIP as `rtd-dm7820-dkms`.
- Versioning: `lamss3` uses `MAJOR.MINOR.PATCH` git tags; toolboxes share the version (one tag releases all in-tree toolboxes). `mit` is in-tree and shares the version; submodule toolboxes declare the `lamss3` version they were tested against in their `lamss_toolbox()` call.

## Developer containers

`core/docker/Dockerfile` (replacing the old VNC/apache/mysql image) builds the CI image plus a user; `lamss docker` is deliberately **not** a subcommand: `docker run -v $PWD:/lamss3 ghcr.io/gobysoft/lamss3-ci:noble` is enough.

## Open questions for the human plan

- CircleCI + `packages.gobysoft.org` hosting: confirmed.
- arm64 builds are **native** (CircleCI arm64 resource classes), not cross-builds as in netsim, so tests run on both architectures.
