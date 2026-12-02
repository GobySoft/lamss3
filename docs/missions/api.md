# Python API

*This page written by Claude*

Mission trees use a handful of names from `lamss.mission`:

| Name | Use |
|---|---|
| `Cruise`, `Fleet`, `Platform`, `Subsystem`, `Component`, `Environment` | base classes of the [concepts](concepts.md) |
| `Process` | one program a component launches |
| `optional(name)` | a component left out, with a note, when no active toolbox defines it |
| `by_mode(sim=..., run=...)` | a component entry that differs between simulation and run time |
| `variant(name)` | the decorator that makes a class a [variant](variants.md) |
| `replace(entries, old, new)`, `remove(entries, old)` | edit an inherited list |
| `MissionError`, `VariantConflict` | errors whose message says what is wrong |

Tools that work with missions use `Registry`, `Toolbox`, `resolve` and `Mission`:

```python
from pathlib import Path
from lamss.mission import Registry, Toolbox, resolve

root = Path("/path/to/lamss3")
toolboxes = ("core", "autonomy", "virtual_ocean", "sonar", "mit")
registry = Registry([Toolbox(t, root / t / "missions") for t in toolboxes]).load()
mission = resolve(registry, "mbat", "two_auv", mode="sim", sets=["warp=10"])
print(mission.to_dict()["fleet"]["platforms"])   # ['resolution', 'macrura', 'unicorn']
value, layers = mission.explain("platform.unicorn.subsystem.main.component.mission_manager.initial_deploy.x")
```

The [`mbat`](../../mit/src/doc/missions/mbat.md) cruise is in the mit toolbox, so the list holds mit and the toolboxes it requires. Give the toolboxes' `missions/` directories as absolute paths. `lamss.mission.workspace.toolboxes(root)` gives the active toolboxes of a checkout, as the command line uses them. Only one registry is active in a process at a time: loading one replaces the `missions` package.

The reference below is generated from the docstrings.

::: lamss.mission
    options:
      show_root_heading: true
      show_submodules: true
      members_order: source
      show_source: false
      show_signature_annotations: true
      separate_signature: true
      filters: ["!^_", "!^cmd_", "!^main$"]
      heading_level: 2
