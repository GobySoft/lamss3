# Layout and registry

*This page written by Claude*

Mission classes live in each toolbox's `missions/` directory, in a tree that mirrors the class hierarchy. The [registry](../../core/src/python/lamss/mission/registry.py) walks the trees of the active toolboxes and registers every class it finds.

## One directory, one class

A directory `x/` holds `x.py`, which defines class `X`. Its subdirectories hold subclasses of `X`; its other `.py` files hold [variants](variants.md) of `X`.

```
core/missions/
├── component/
│   ├── interprocess/interprocess.py      class Interprocess(Component)
│   ├── logging/logging.py                class Logging(Component)
│   └── acomms/acomms.py                  class Acomms(Component)
│       └── udp/udp.py                    class UdpAcomms(Acomms)
├── platform/
│   ├── auv/auv.py                        class Auv(Platform)
│   └── topside/topside.py                class Topside(Platform)
├── environment/synthetic/synthetic.py    class Synthetic(Environment)
├── fleet/example_fleet/example_fleet.py  class ExampleFleet(Fleet)
└── cruise/example/example.py             class Example(Cruise)

autonomy/missions/
└── platform/auv/                         (no auv.py: Auv comes from core)
    └── propellor/propellor.py            class Propellor(Auv)
        └── bluefin21/bluefin21.py        class Bluefin21(Propellor)

mit/missions/
├── platform/auv/propellor/bluefin21/     (Bluefin21 comes from autonomy)
│   └── mit_bluefin21/mit_bluefin21.py    class MitBluefin21(Bluefin21)
│       ├── macrura/macrura.py            class Macrura(MitBluefin21)
│       └── unicorn/unicorn.py            class Unicorn(MitBluefin21)
├── fleet/mit_bf21/mit_bf21.py            class MitBf21(Fleet)
│   └── mit_bf21_two_auv.py               @variant("two_auv") class MitBf21TwoAuv(MitBf21)
└── cruise/mbat/mbat.py                   class Mbat(Cruise)
    ├── mbat_ci.py                        @variant("ci") class MbatCi(Mbat)
    └── mbat_two_auv.py                   @variant("two_auv") class MbatTwoAuv(Mbat)
```

An excerpt of the core, autonomy and mit trees. The mit classes, those of the [MBAT](../../mit/src/doc/missions/mbat.md) cruise, are loaded once the mit toolbox is active: `lamss toolbox activate mit`, which also activates the toolboxes it requires (autonomy, virtual_ocean and sonar).

- The top-level directories are the concept kinds: `cruise/`, `fleet/`, `platform/`, `subsystem/`, `component/` and `environment/`. Their base classes are built into `lamss.mission`, so no toolbox defines `cruise/cruise.py`.
- `data/`, `build/`, `log/`, `run/` and `test/` are reserved at any depth and hold no classes; a class keeps its data files in a `data/` beside it (`environment/atlantic/mass_bay/data/`). Templates live beside the class that uses them, or in `component/` itself for those every component may include ([Templates](templates.md#where-templates-are-found)). Directories starting with `.` or `_` are skipped, as are `.py` files starting with `_`.
- Any other top-level directory is an error.
- Under `environment/`, a `component/` subtree holds components that simulate the environment (`environment/component/ocean_model/...`); its classes are components.

## The `missions` package

The trees of all active toolboxes are importable together as one Python package, `missions`, whatever toolbox a file is in:

```python
# mit/missions/platform/auv/propellor/bluefin21/mit_bluefin21/mit_bluefin21.py
from missions.component.acomms.udp import UdpAcomms              # core/missions/component/acomms/udp/udp.py
from missions.component.sonar.passive import PassiveSonar        # sonar/missions/component/sonar/passive/passive.py
from missions.platform.auv.propellor.bluefin21 import Bluefin21  # autonomy/missions/platform/auv/propellor/bluefin21/bluefin21.py
...


class MitBluefin21(Bluefin21):
    components = Bluefin21.components + [UdpAcomms, AuvBehaviors, PassiveSonar]
    ...
```

`x/x.py` is the code of package `missions.<path>.x`, so `from missions.platform.auv.propellor.bluefin21 import Bluefin21` works. A variant file is a module of that package: `from missions.cruise.mbat.mbat_ci import MbatCi`.

Import the classes a concept uses: `fleet = MitBf21`, `requires = [Interprocess]`. Name a class instead only when it is in a toolbox that may be inactive, where the import would fail: `fleet = "mit_bf21"`, `requires = ["mission_manager"]`, `components = [optional("viewer")]`.

## Toolboxes extend each other's trees

A toolbox adds to another's tree by placing a directory at the same path. Above, `autonomy` has `platform/auv/propellor/` beneath `core`'s `platform/auv/`, without an `auv.py` of its own, and `mit` has `mit_bluefin21/` beneath autonomy's `platform/auv/propellor/bluefin21/`. The active toolboxes are `core` and those listed in `.lamss/toolboxes` (see [`lamss toolbox`](../tool/toolbox.md)); a toolbox without a `missions/` directory contributes nothing.

```mermaid
flowchart LR
  subgraph core [core/missions]
    ca[platform/auv/auv.py]
  end
  subgraph autonomy [autonomy/missions]
    ap[platform/auv/propellor/propellor.py]
    ab[platform/auv/propellor/bluefin21/bluefin21.py]
  end
  subgraph mit [mit/missions]
    mb[platform/auv/propellor/bluefin21/mit_bluefin21/mit_bluefin21.py]
    mm[.../mit_bluefin21/macrura/macrura.py]
  end
  ca --> m1[missions.platform.auv]
  ap --> m2[missions.platform.auv.propellor]
  ab --> m3[missions.platform.auv.propellor.bluefin21]
  mb --> m4[missions.platform.auv.propellor.bluefin21.mit_bluefin21]
  mm --> m5[missions.platform.auv.propellor.bluefin21.mit_bluefin21.macrura]
  m1 & m2 & m3 & m4 & m5 --> reg[registry:<br/>platform/auv = auv<br/>platform/auv/propellor = propellor<br/>...<br/>platform/auv/propellor/bluefin21/mit_bluefin21/macrura = macrura]
```

## Lookup by path and by name

Each class is registered by its path (`platform/auv/propellor/bluefin21/mit_bluefin21/macrura`) and by its short name, the last part of the path (`macrura`). Anywhere a concept can be named, a string with a `/` is a path, otherwise a short name (or a top-level path such as `platform`, the built-in base).

`python3 -m lamss.mission list` shows the cruises of the active toolboxes, here with mit active:

```
$ python3 -m lamss.mission list
example  core
mbat     mit           ci, two_auv
```

## Rules the registry enforces

Loading fails, naming the file, when:

| Problem | Example message |
|---|---|
| two classes have the same short name | `name clash: component/udp (extra) and component/acomms/udp (core) are both 'udp'` |
| the same file exists in two toolboxes | `... ImportError: missions.platform.auv is defined twice: core/missions/platform/auv/auv.py and extra/missions/platform/auv/auv.py` (paths shortened) |
| a class does not subclass its parent directory's class | `Boat (...) must subclass Auv, the class of the directory above it` |
| a class is under the wrong tree | `Thing (...) is under platform/ but is not a Platform` |
| `x.py` defines several concept classes | `... defines A, B; a directory holds one class` (unless exactly one is named after the directory: `example_fleet/` → `ExampleFleet`) |
| `x.py` defines none | `... defines no concept class` |
| another `.py` file holds a class that is not a `@variant` | `Spare (...) is neither cruise/mbat's class (which belongs in mbat.py) nor a @variant` |
| a file fails to import | `cannot load missions.component.broken (.../broken.py:2): NameError: ...` |

Only classes defined in a file count; imported ones are ignored, so `propellor.py` can import `Auv`.

Short names are global across toolboxes, so choose specific ones: a component directory is also the component's name in the mission (see [Concepts](concepts.md#names)).
