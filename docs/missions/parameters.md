# Parameters

*This page written by Claude*

Every resolved concept has `params`: its parameters merged from several layers, each an explicit dictionary from one source. Because each layer is kept, `--explain` can say where any value came from. The code is in [`params.py`](../../core/src/python/lamss/mission/params.py) and [`resolve.py`](../../core/src/python/lamss/mission/resolve.py).

The examples use the [`mbat`](../../mit/src/doc/missions/mbat.md) cruise, which needs the mit toolbox active: `lamss toolbox activate mit`, which also activates the toolboxes it requires (autonomy, virtual_ocean and sonar).

## Precedence

```mermaid
flowchart LR
  d[default<br/>component, subsystem,<br/>environment classes] --> p[platform<br/>platform classes,<br/>base first] --> f[fleet] --> c[cruise] --> v[variant] --> s["--set"]
```

Later layers override earlier ones; within one kind, later layers override earlier ones (a subclass's `params` over its base's).

| Kind | Comes from |
|---|---|
| `default` | `params` of a component, subsystem or environment class and its bases |
| `platform` | `params` of a platform class and its bases; specs in a platform's lists, such as `Macrura`'s `MoosLink(inputs=[...], outputs=[...])`; its `overrides` |
| `fleet` | `params` of the fleet class; specs in its `platforms` (`Macrura(topside="resolution")`); its `overrides` |
| `cruise` | `params` of the cruise class; specs in its `fleet` and `environment`; its `overrides` |
| `variant` | anything a [variant](variants.md) class sets (`params`, `overrides`, specs), wherever the class sits |
| `node` | this machine's settings in `.lamss/node.yml` (see [below](#this-machines-settings)) |
| `set` | `--set key=value` on the command line |

So a value set by a variant beats one from the cruise's `overrides` even when the variant is of a platform, and `--set` beats everything.

## Merging

- Nested dictionaries merge key by key: a cruise with `params = {"datum": {"lat": 42.4}}` keeps the default `datum.lon`.
- Any other value, lists included, replaces what was there.
- Values must be plain data: strings, numbers, booleans, `None`, lists and dictionaries. Keys are non-empty strings without `.`.

## Overriding a parameter

Three ways, besides a subclass's own `params`:

```python
class MitBf21(Fleet):
    platforms = [Resolution, Macrura(topside="resolution")]          # a spec: this use only


@variant("two_auv")
class MitBf21TwoAuv(MitBf21):
    platforms = MitBf21.platforms + [Unicorn(topside="resolution")]
    overrides = {"platform.unicorn.subsystem.frontseat_sim.component.frontseat_sim.launch.x": 600,
                 "platform.unicorn.subsystem.main.component.mission_manager.initial_deploy.x": 600}
```

```sh
python3 -m lamss.mission show mbat --set platform.macrura.modem_id=5 --set warp=20
```

- A spec's keyword arguments override that component's, platform's or subsystem's parameters where it is listed.
- `overrides` and `--set` take **dotted keys**: a path into the mission dictionary, such as `platform.unicorn.subsystem.main.component.mission_manager.initial_deploy.x`. A key whose first part is not `cruise`, `fleet`, `environment` or `platform` is a cruise parameter, so `warp=20` is `cruise.warp=20`. A dotted key can also reach inside a dictionary parameter: `--set cruise.datum.lat=42.4`.
- `--set` values are parsed as YAML: `3` is a number, `true` a boolean, `{lat: 1, lon: 2}` a dictionary, `ship` a string.
- An override may only change a parameter that a lower layer defines. A typo is an error, with the known keys:

```
$ python3 -m lamss.mission show mbat --set platform.macrura.modem_idd=3
lamss mission: error: --set platform.macrura.modem_idd sets 'modem_idd' on platform.macrura, which has no such parameter (known: modem_id, topside, type)
```

  A class's own `params` can add new parameters; only specs, `overrides` and `--set` are checked.
- `overrides` keys for the environment are ignored in `run` mode, where there is none.
- *This item written by Claude.* A platform's `overrides` are relative to the platform, so they apply to every use of it, under the name its fleet gives it. Keys for a subsystem the mode leaves out are ignored. `MacruraHydroMAN` hands navigation to HydroMAN with:

  ```python
  overrides = {"subsystem.main.component.frontseat.publish_nav": False,
               "subsystem.main.component.mission_manager.navigating_with_hydroman": True,
               "subsystem.nav.component.hydroman.model": MODEL}
  ```

## This machine's settings

*This section written by Claude*

`.lamss/node.yml`, which git does not track, holds what this machine would otherwise give with `--set` every time, such as a vehicle computer's address. Its settings are under `sim:`, `run:` and `replay:`, so a vehicle's real addresses never reach a simulation. The keys are those `--set` takes, dotted or nested:

```yaml
platform: macrura
run:
  platform_settings:
    subsystem.main.component.frontseat.huxley_address: <vehicle computer>
  platform.resolution.subsystem.main.component.acomms.serial_port: /dev/ttyUSB2
```

- `platform:` names the platform this machine runs. At run time it is the default for `--platform`, so `lm m run mbat` on Macrura's computer starts Macrura; a `--platform` given on the command line still wins, and simulation ignores it.
- `platform_settings:` keys are relative to that platform, as a platform's `overrides` are; `platform.macrura.` is put in front of each.

- They form the `node` layer, below `--set`, so the command line still wins; `--explain` names `.lamss/node.yml` as their source.
- A key for a platform that is not in the cruise, or for a subsystem the mode leaves out, is skipped, so one file serves every cruise a machine runs. Any other unknown key is an error, as with `--set`.

## `--explain`

`show --explain KEY` prints the final value and every layer that set it, lowest first, marking the winner, with the file and line that set each one:

```
$ python3 -m lamss.mission show mbat ci --set warp=5 --explain cruise.warp
cruise.warp = 5
  cruise    Cruise.params  warp = 1           core/src/python/lamss/mission/concept.py:240
  variant   MbatCi.params  warp = 2           mit/missions/cruise/mbat/mbat_ci.py:13
  set       --set warp     warp = 5  <- wins

$ python3 -m lamss.mission show mbat --explain platform.macrura.topside
platform.macrura.topside = resolution
  platform  Auv.params         topside = null                 core/missions/platform/auv/auv.py:13
  fleet     MitBf21.platforms  topside = resolution  <- wins  mit/missions/fleet/mit_bf21/mit_bf21.py:12
```

A dictionary key lists each of its leaves:

```
$ python3 -m lamss.mission show mbat --explain datum
datum = {lat: 42.40587, lon: -70.5619}
  cruise    Cruise.params  datum.lat = 0.0                core/src/python/lamss/mission/concept.py:240
  cruise    Cruise.params  datum.lon = 0.0                core/src/python/lamss/mission/concept.py:240
  cruise    Mbat.params    datum.lat = 42.40587  <- wins  mit/missions/cruise/mbat/mbat.py:14
  cruise    Mbat.params    datum.lon = -70.5619  <- wins  mit/missions/cruise/mbat/mbat.py:14
```

`--explain` is repeatable. An unknown key is an error that lists the known parameters, or the concepts the key could have meant.

### Everything in the mission

Any key `show` prints can be explained, not only parameters:

| Key | Explained by |
|---|---|
| a parameter | its layers, as above |
| a concept (`platform.macrura`, `...component.logging`) | the list that named it (`MitBf21.platforms`, `Auv.components`), the variant that replaced its class, and its class and file |
| `name` | the name given in the list (`Macrura('m2')`), or the class's registered name |
| a value from `derived()` | the class whose `derived()` computes it (derived values cannot be set) |
| an allocated port (`...subsystem.main.ports.moosdb`) | the range it came from: `cruise.port_base` or `cruise.port_ranges.<range>` |
| `fleet.platforms` | the fleet's `platforms` list |
| `mode`, `variant` | the command |

```
$ python3 -m lamss.mission show mbat two_auv --explain fleet
fleet = MitBf21TwoAuv
  listed    Mbat.fleet                                           fleet = MitBf21TwoAuv           mit/missions/cruise/mbat/mbat.py:12
  variant   MitBf21TwoAuv replaces MitBf21 (variant two_auv)     fleet = MitBf21TwoAuv           mit/missions/fleet/mit_bf21/mit_bf21_two_auv.py:12
  class     MitBf21TwoAuv (mit:fleet/mit_bf21/mit_bf21_two_auv)  fleet = MitBf21TwoAuv  <- wins  mit/missions/fleet/mit_bf21/mit_bf21_two_auv.py:12
```

A key with `*`, `?` or `[...]` is a pattern: every matching key is printed on one line with its value and the source that wins, with its file and line (for a concept, all of its sources). `*` matches across dots:

```
$ python3 -m lamss.mission show mbat two_auv --explain 'platform.*.topside'
platform.macrura.topside = resolution                                           <- fleet  MitBf21.platforms (mit/missions/fleet/mit_bf21/mit_bf21.py:12)
platform.macrura.subsystem.main.component.mission_manager.topside = resolution  <- derived  MissionManager.derived() (autonomy/missions/component/mission_manager/mission_manager.py:23)
platform.unicorn.topside = resolution                                           <- variant  MitBf21TwoAuv.platforms (mit/missions/fleet/mit_bf21/mit_bf21_two_auv.py:13)
platform.unicorn.subsystem.main.component.mission_manager.topside = resolution  <- derived  MissionManager.derived() (autonomy/missions/component/mission_manager/mission_manager.py:23)
```

`show --explain-all` does the same for the whole mission, in the order `show` prints it: a complete account of where every value came from.

The line is that of the value itself where it is written literally: a `params` keyword or dictionary key, an entry in a list (`Macrura(topside="resolution")`), a dotted key in `overrides`. A value built in code (a comprehension, `{**Base.params, ...}`) points at the line of its assignment instead. Files in the checkout are shown relative to it, the engine's own defaults elsewhere as `lamss/mission/...`; `--set`, the mode and the variant have no file.
