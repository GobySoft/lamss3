# Variants

*This page written by Claude*

A variant is a named alternative of a concept, applied only when asked for: a fleet with one more vehicle, a cruise at twice real time. It is a subclass of the concept, decorated with `@variant("<name>")`, in its own file beside the concept's class. The code is in [`variant.py`](../../core/src/python/lamss/mission/variant.py).

The examples use the [`mbat`](../../mit/src/doc/missions/mbat.md) cruise, which needs the mit toolbox active: `lamss toolbox activate mit`, which also activates the toolboxes it requires (autonomy, virtual_ocean and sonar).

```python
# mit/missions/cruise/mbat/mbat_ci.py
from lamss.mission import variant

from missions.cruise.mbat import Mbat


@variant("ci")
class MbatCi(Mbat):
    params = {"warp": 2}
```

```sh
python3 -m lamss.mission show mbat ci
```

Only one variant is named on the command line, after the cruise. Every runnable configuration therefore has a name, a file and a history.

## What a variant can change

Anything its class can set:

- **parameters**: `params` and `overrides`. These form the `variant` layer, which beats the cruise and fleet (see [Parameters](parameters.md#precedence)).
- **lists**: `components`, `sim_components`, `run_components`, `replay_components`, `subsystems`, a fleet's `platforms`. A variant can extend an inherited list, as `MitBf21TwoAuv` [below](#variants-of-cruises-and-fleets) does, or edit it with two helpers, each taking a class, spec or name. For instance, variants of `Macrura` (not in the repository) could read:

  ```python
  @variant("no_sonar")
  class MacruraNoSonar(Macrura):
      components = remove(Macrura.components, PassiveSonar)


  @variant("slow_health")
  class MacruraSlowHealth(Macrura):
      components = replace(Macrura.components, Health, Health(request_interval=30))
  ```

  `replace(entries, old, new)` puts `new` in `old`'s place, which also swaps one implementation for another (another `frontseat/` component for `BluefinFrontseat`). Both raise an error when `old` is not in the list.
- **methods**, like any subclass.
- *This item written by Claude.* **a recording**: a cruise variant's `recording` names a session recorded at sea, whose datum and other parameters it sets and whose logs `lamss mission replay` plays ([Recordings](concepts.md#recordings)). `icex20`'s `tethered` and `untethered` are such variants.

A spec that a variant adds (`Unicorn(topside="resolution")`) is in the variant layer; an entry it inherits from its base keeps the base's precedence.

## How a variant is applied

Asking for a variant replaces each concept it changes by the variant class wherever the cruise uses it: `two_auv` replaces the fleet `MitBf21` by `MitBf21TwoAuv`, still named `mit_bf21`. A variant of a platform replaces it the same way, keeping the overrides and name of the spec that listed it.

- *This item written by Claude.* A variant of a class also applies to each subclass of it that the cruise uses, unless the subclass has a variant of that name of its own. `displays` and `netsim` are variants of `MitTopside`, so both its ships, Resolution and Pelagia, get them. The engine builds the subclass's variant, `ResolutionDisplays`, from the variant and the subclass: the variant's changes to its base's lists are applied to the subclass's own lists, as for a [combination](#combining-variants), and its `params` and `overrides` are in the variant layer. A change that clashes with the subclass's own list is an error: give the subclass its own variant.
- One name may be defined for several concepts, once each, and they are applied together: `morpheus_hydroman` is a variant of both the fleet, which puts Morpheus in Macrura's place, and Morpheus, which navigates with HydroMAN. Defining it twice for one concept is an error.
- The variant must change something the cruise uses: `python3 -m lamss.mission show example ci` fails with `variant 'ci' does not apply to cruise example (it changes cruise/mbat)`.
- *This item written by Claude.* It must apply fully, or the cruise is refused with `variant '<name>' only partly applies to cruise <cruise>`:
  - every kind of concept it changes somewhere (cruise, fleet, environment, platform, component), it must also change in this cruise. A `ci` that changes the cruise `Mbat` and the platform Macrura is refused for another cruise using Macrura until that cruise has its own `ci`. A platform variant that sets its own subsystems' parameters needs no such half: it does that in its `overrides` (see [Parameters](parameters.md#overriding-a-parameter));
  - every platform type it changes (`topside`, `auv`), it must change on every platform of that type in this cruise. A `radio` variant of `Resolution` alone would be refused for a cruise whose fleet also has Pelagia.
  In `run` mode, where there is no environment, a variant's environment half is not required. `list` shows only the variants that apply fully.
- An unknown name lists the known ones: `show mbat nope` fails with `no variant named 'nope' (variants: ci, two_auv)`.
- Variant names are letters, digits and `_`.

`list` shows, for each cruise, the variants that apply to it:

```
$ python3 -m lamss.mission list mbat
note: platform.resolution.subsystem.main: optional component 'viewer' left out (no active toolbox defines it)
mbat (mit): fleet mit_bf21, environment mass_bay
  resolution/main: interprocess, health, logging, view_message, acomms
  macrura/main: interprocess, health, logging, view_message, node_report, mission_manager, ivp, frontseat, acomms, auv_behaviors, sonar
  macrura/frontseat_sim: interprocess, health, logging, frontseat_sim, gps_sim, bathymetry
  macrura/sensor_sim: interprocess, health, logging, targets, passive_sonar_sim, moos_link
  variants: ci, two_auv
```

(The note is on stderr: `Topside`'s `optional("viewer")` comes from the gui toolbox, which is not active here.)

## Combining variants

A combination is a variant of its own that inherits from the variants it combines, here the two `Macrura` variants above and a third:

```python
@variant("modem")
class MacruraModem(Macrura):
    params = {"modem_id": 5}


@variant("quiet")
class MacruraQuiet(MacruraNoSonar, MacruraSlowHealth, MacruraModem):
    pass
```

Its lists are merged from each parent's changes to the common base, in place, so it needs no body. With `quiet`, macrura loses `sonar`, its `health` gets `request_interval: 30` and it gets `modem_id: 5`:

```mermaid
flowchart LR
  base["Macrura.components<br/>interprocess, health, ...,<br/>auv_behaviors, sonar"]
  n["MacruraNoSonar<br/>remove PassiveSonar"]
  h["MacruraSlowHealth<br/>replace Health with<br/>Health(request_interval=30)"]
  m["MacruraModem<br/>modem_id=5"]
  base --> n & h & m
  n & h & m --> c["MacruraQuiet<br/>interprocess, health (30), ...,<br/>auv_behaviors<br/>modem_id=5"]
```

When two parents change the same thing differently (replace one component with different ones, set one parameter to different values, change the same spec), defining the class fails at import with every conflict listed. Combining `MacruraSlowHealth` with a `MacruraFastHealth` that uses `Health(request_interval=1)`:

```
variant MacruraMixed (mixed) combines MacruraSlowHealth, MacruraFastHealth, which conflict; set these in MacruraMixed to resolve them:
  components: Health is changed by both MacruraSlowHealth and MacruraFastHealth
```

Setting the attribute in the combination resolves it:

```python
@variant("mixed")
class MacruraMixed(MacruraSlowHealth, MacruraFastHealth):
    components = replace(Macrura.components, Health, Health(request_interval=10))
```

The parents must be variants of the same concept; a cruise variant and a platform variant cannot be combined into one class.

## Variants of cruises and fleets

They work the same way. `mbat` has `ci`, above, and the fleet has `two_auv`, which adds Unicorn. The acomms cycle is derived from the fleet, so Unicorn gets its slot with no cruise half (see [`acomms`](../../core/src/doc/missions/components.md#acomms)):

```python
# mit/missions/fleet/mit_bf21/mit_bf21_two_auv.py
@variant("two_auv")
class MitBf21TwoAuv(MitBf21):
    platforms = MitBf21.platforms + [Unicorn(topside="resolution")]
    overrides = {"platform.unicorn.subsystem.frontseat_sim.component.frontseat_sim.launch.x": 600,
                 "platform.unicorn.subsystem.main.component.mission_manager.initial_deploy.x": 600}
```

A fleet variant could likewise remove a platform, with `remove(MitBf21.platforms, Macrura)`.
