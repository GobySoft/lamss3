# lamss mission

*This page written by Claude*

`lamss mission` (`lm m`) lists, generates, starts, watches, tests, replays and stops missions.

```sh
lm m list                              # cruises and the variants that apply to each
lm m show harbor quick                 # the resolved mission
lm m sim harbor                        # generate and start every platform on this machine
lm m status
lm m tail -f shore_main:daemon
lm m stop
lm m test pair                         # the cruise's goby test files against a fresh instance
lm m replay harbor --from harbor       # play back what the harbor instance recorded
lm m replay icex20 untethered          # play a session recorded at sea
lm m visualize harbor                  # draw it: harbor.svg
```

It runs `python3 -m lamss.mission` from the install prefix (`build/usr`) with that prefix's `bin`, `lib` and Python directories first on `PATH`, `LD_LIBRARY_PATH` and `PYTHONPATH`, and `LAMSS_ROOT` and `LAMSS_PREFIX` set, passing every argument through; so build first (`lm b`). The mission classes and templates are read from the checkout, not the prefix, so an edit to them needs no rebuild. The checkout is found as for the other commands, from the current directory upward.

Every subcommand takes `--help`. Errors print `lamss mission: error: <what is wrong>` and exit with status 1. Output is coloured on a terminal, unless `NO_COLOR` is set.

The examples use the test fixture checkout [`core/src/test/mission/fixtures/render`](../../core/src/test/mission/fixtures/render) (cruise `harbor`, whose processes are `sleep`); those of `test` use [`fixtures/goby`](../../core/src/test/mission/fixtures/goby) (cruise `pair`: two platforms, each running `gobyd`). To try them there, copy it first, since generating writes into it, and run the package directly:

```sh
cp -r core/src/test/mission/fixtures/render /tmp/harbor
LAMSS_ROOT=/tmp/harbor PYTHONPATH=$PWD/core/src/python python3 -m lamss.mission list
```

## Common arguments

| Argument | Meaning |
|---|---|
| `cruise` | a cruise's name, as `list` shows it |
| `variant` | optional: one [variant](variants.md) name |
| `--set KEY=VALUE` | override a parameter (repeatable); see [Parameters](parameters.md#overriding-a-parameter) |
| `--platform P` | only this platform (repeatable) |
| `--subsystem S` | only subsystems of this name (repeatable) |
| `--instance NAME` | name of the output and run directories, default `<cruise>[_<variant>]` ([Output](output.md#instances)) |

Notes about optional components left out (`note: ... optional component 'viewer' left out`) go to stderr.

## list

```
lamss mission list [cruise [variant]] [--mode sim|run|replay]
```

Without a cruise, one line per cruise: its name, its toolbox and the variants that apply to it. With one, its fleet and environment, each platform's subsystems with their components in the mode (`sim` unless `--mode` says otherwise), and its variants; with a variant too, the platforms with that variant, and its [recording](concepts.md#recordings) if it has one. `lm m list icex20 untethered --mode replay` shows what a replay of that session starts.

```
$ lm m list
harbor  extra         quick
$ lm m list harbor
harbor (extra, sim): fleet duo
  shore/main: daemon, moos, app
  buoy/main: daemon, moos, app
  buoy/sensors: daemon
  variants: quick
```

## show

```
lamss mission show cruise [variant] [--set KEY=VALUE]... [--mode sim|run|replay] [--explain KEY]...
```

Prints the resolved mission dictionary as YAML (as `mission.yaml` holds it). `--mode run` resolves it for run time. `--explain KEY` prints, instead, every layer that sets `KEY` and which wins ([Parameters](parameters.md#--explain)):

```
$ lm m show harbor --explain port_base
port_base = 24000
  cruise    Cruise.params  port_base = 9000
  cruise    Harbor.params  port_base = 24000  <- wins
```

## generate

```
lamss mission generate cruise [variant] [--set KEY=VALUE]... [--mode sim|run|replay]
                       [--platform P]... [--subsystem S]... [--instance NAME] [--explain KEY]...
```

Writes `missions/build/<instance>/` ([Output](output.md)) and starts nothing. `--mode run` needs `--platform`. With `--explain`, it explains instead of generating, as `show` does.

```sh
lm m generate harbor quick                                 # build/harbor_quick/
lm m generate harbor --platform buoy --subsystem sensors   # only buoy/sensors
lm m generate harbor --mode run --platform buoy            # build/harbor/run/supervisord.conf
```

## sim

```
lamss mission sim cruise [variant] [--set KEY=VALUE]... [--platform P]... [--subsystem S]...
                  [--instance NAME] [--generate] [--execute] [--foreground] [--wait SECONDS]
```

Generates the mission in `sim` mode and starts the selected subsystems (by default every subsystem of every platform) under one supervisord on this machine, then waits until every process is `RUNNING` ([Output](output.md#starting)).

| Option | Effect |
|---|---|
| `--generate` | only generate, as `generate` does |
| `--execute` | start what was generated before, without generating |
| `--foreground` | keep supervisord in the foreground until Ctrl-C, SIGINT or SIGTERM |
| `--wait SECONDS` | how long processes may take to reach `RUNNING` (default 60) |

```sh
lm m sim harbor --set warp=10
lm m sim harbor quick --set port_base=25000 --set port_ranges.supervisor=51001   # beside a running harbor
```

## run

```
lamss mission run cruise [variant] --platform P [--subsystem S]... (options as for sim)
```

The same in `run` mode, for a vehicle or topside computer: no environment, `run`-mode subsystems and components, and only the named platform's subsystems. `--platform` is required.

```sh
lm m run harbor --platform buoy --subsystem main
```

## replay

*This section written by Claude*

```
lamss mission replay cruise variant [--rate R] [--start-from SECONDS] [--convert] [--rerun APPS] [--check | --test-file FILE]...
                       (options as for sim) [-- goby test run options]
lamss mission replay cruise [variant] --from INSTANCE [--rate R] [--start-from SECONDS] [--rerun APPS] [--check | --test-file FILE]...
                       (options as for sim) [-- goby test run options]
```

Starts the fleet in `replay` mode, where only the components that may run on recorded data are started ([Modes](concepts.md#modes-simulation-run-time-and-replay)), and each subsystem's `replay` component plays back a log. The replay is an instance of its own, `<cruise>[_<variant>]_replay`, with its own logs.

- **A recorded session**: the variant names a [recording](concepts.md#recordings), and each of its nodes' converted logs plays into its platform, `~/.cache/lamss/cruise-data/<archive>/converted/<session>/<node>.goby` (`$LAMSS_CRUISE_DATA_CACHE` moves the cache). Logs that are missing are first made with `lamss data convert <archive> <session> --node <node>`, which downloads what it needs; `--convert` makes them again. A node whose log does not convert is left out with a note, and the others play. Every log is aligned to the session's start, so a node whose log starts earlier has its beginning skipped.
- **`--from INSTANCE`**: each subsystem plays the newest `goby_logger` file it recorded in `INSTANCE`, an instance name, its run directory or that directory's `log/`.

```sh
lm m replay icex20 untethered                  # a session of 11 March 2020
lm m sim icex20 && lm m stop icex20            # record
lm m replay icex20 --from icex20               # play it back; Liaison shows the recorded fleet
```

Where `goby_playback` supports it (GobySoft/goby3#543), the times inside the messages are shifted so the recording starts now. `--rate` plays faster or slower, and `--start-from` starts that many seconds in. The component's parameters (`platform.<p>.subsystem.<s>.component.replay.*`) also set `start_from_offset`, `group_regex` and a `group_map` of recorded groups to publish elsewhere. By default the `::out` groups are withheld, because they are the gateway's inputs to the MOOSDB and their translations are already in the recording. While a log plays, the subsystem's gateway also loads `liblamss_replay_moos_gateway_plugin.so`, when it is installed, to post the recorded MOOS variables of a converted log into the MOOSDB (`replay.gateway_plugin`: `auto`, `true` or `false`).

*This section written by Claude*

`--rerun APPS` (comma-separated) also runs those components on the recording, in the configuration their component gives them in replay: `tracker` or `icex_tracker`, for example, names `icex_tracker` (a name, or the last part of it). Only a component that declares its recorded outputs (`replay_outputs`) can be run again; the replay publishes those recorded groups on `lamss::replay::reference::<group>` instead, so the new output and the recorded one stand side by side in the log and on the map.

```sh
lm m replay icex20 --from icex20 --rerun tracker,optimizer
lm m replay icex20 untethered --rerun tracker,optimizer   # on a 2020 session's Micro-Modem receptions
python3 -m lamss_icex.compare_tracking icex/missions/log/icex20_replay -l build/usr/lib/liblamss_core_protobuf.so -l build/usr/lib/liblamss_icex_protobuf.so
```

`--check` is for tests. It moves the instance to free ports, waits for every recording to end (`--check-timeout`, default 600 s), stops, and compares each played subsystem's new log with what it recorded from its start offset on: every recorded message must have been published again, in the same order, unchanged except for shifted times (with `--rerun`, among the re-run components' own messages). It exits 1 if not.

*This paragraph written by Claude*
`--test-file FILE` (repeatable) is the replay's [`test`](#test): on free ports, `goby test run` runs each file against the replay, started as the test's fixture, and arguments after `--` go to it. `--goby` names the goby tool.

## test

```
lamss mission test [options] cruise [variant] [-- goby test run options]
```

Generates the mission as its own instance, `<cruise>[_<variant>]_test`, on a free block of ports, and runs each of the cruise's `goby test` files against it, starting and stopping the mission around each file ([Testing](testing.md)). Exits with the worst `goby test` status: 0 when every test passed, 1 when one failed, 2 when one could not run.

| Option | Effect |
|---|---|
| `--test-file FILE` | run this file instead of the cruise's `test/` directory (repeatable) |
| `--wait SECONDS` | how long processes may take to reach `RUNNING` (default 60) |
| `--goby GOBY` | the `goby` tool (default: `goby` on `PATH`) |
| `--set port_base=N`, `--set port_ranges.<range>=N` | use these ports instead of free blocks |
| `-- ...` | everything after `--` goes to `goby test run` |

`--set`, `--platform`, `--subsystem` and `--instance` work as for `sim`.

```sh
lm m test pair
lm m test pair --test-file ~/checks/crossed.yml --instance crossed
lm m test pair -- -o JSON --output_file report.json
```

## visualize

*This section written by Claude*

```
lamss mission visualize cruise [variant] [--set KEY=VALUE]... [--mode sim|run|replay]
                        [--platform P]... [--subsystem S]... [-o FILE]
                        [--depth platform|subsystem|component|process] [--params key|all|none]
                        [--explain]
```

Draws the resolved mission, as `show` prints it, as a [Graphviz](https://graphviz.org) graph: the cruise, its fleet and environment, then one box per platform and, inside it, one per subsystem with its components and their processes.

![The example cruise, with the gui toolbox active](visualize-example.svg)

| Drawn | Meaning |
|---|---|
| a node's first lines | its name and class |
| small grey lines | key parameters (the cruise's datum and warp, a platform's type and modem_id, a subsystem's allocated ports) and every parameter set outside the concept's own classes |
| yellow, `A → B (v)` | class `B` of variant `v` put in place of `A` |
| yellow, `added by v` | added by variant `v` (with what it holds) |
| dashed | a sim-only or run-only subsystem or component |
| grey, dashed | an `optional()` component that no active toolbox defines, left out |
| green dashed edge | the environment's simulators joining a subsystem |
| dashed edge `topside` | a platform's `topside` |
| purple edge | a `moos_link` component, with its input and output variable counts |
| blue dotted edge | the acomms slots between two modems, both ways when each sends to the other |

| Option | Effect |
|---|---|
| `-o FILE` | the file to write, its format from the extension: `.svg` (default `<cruise>[_<variant>].svg`), `.png`, `.pdf`, or `.dot` for the DOT text alone; `-` prints the DOT text |
| `--depth` | stop at platforms, subsystems, components or (default) processes |
| `--params` | `key` (default) as in the table above, `all` for every parameter, `none` |
| `--explain` | add each concept's class file and the list that names it to its tooltip (hover in an SVG viewer) |
| `--platform`, `--subsystem` | only these; an edge to a platform left out ends at a grey stub |

The graph is written as DOT and rendered with Graphviz's `dot`, which the command looks for on `PATH`. Without it, only the `.dot` file is written, with a note on installing Graphviz (`sudo apt install graphviz`). The DOT text depends only on the mission, so it can be compared between commits.

```sh
lm m visualize harbor                              # harbor.svg and harbor.dot
lm m visualize harbor quick -o quick.png
lm m visualize harbor --platform buoy --depth component
lm m visualize harbor -o - | dot -Tpdf -o harbor.pdf
```

## status

```
lamss mission status [instance]
```

Lists every process of each running instance (or of the one named) with its state, and the instance's [web page](output.md#supervisords-web-page). Exits 0 when every process is `RUNNING`, 3 otherwise or when none is running.

```
$ lm m status
harbor (/home/me/lamss3/extra/missions/run/harbor) http://127.0.0.1:51000/:
  buoy_main:app                            RUNNING   pid 4127, uptime 0:00:12
  ...
```

## tail

```
lamss mission tail [program] [-f] [--instance NAME]
```

Prints a process's output; `-f` follows it. A program is named `<platform>_<subsystem>:<process>` (`shore_main:daemon`), or by its process name alone when that is unique (`gobyd`). Without a program, the last 40 lines of supervisord's own log. `--instance` is needed when several instances are running.

## stop

```
lamss mission stop [instance]
```

Stops supervisord and every process of the instance; the instance is needed when several are running.
