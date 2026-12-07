# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Draws a resolved mission as a Graphviz graph: cruise, fleet, platforms, subsystems, components and
processes, the environment, and the topside, MOOS link and acomms relations between them.

The DOT text is written here, so drawing needs no Python package; only rendering it to an image
needs Graphviz's `dot`. The output follows the mission's own order and holds no addresses or
timestamps, so the same mission always gives the same text.
"""

from __future__ import annotations

import html
import shutil
import subprocess
from pathlib import Path
from typing import Any, Iterable, Optional, Sequence

import yaml

from .concept import Component
from .errors import MissionError
from .location import class_location, locate
from .params import Params
from .render import select
from .resolve import Mission
from .variant import applied_variant, is_variant, variant_name

DEPTHS = ("platform", "subsystem", "component", "process")
PARAMS = ("key", "all", "none")
FORMATS = ("svg", "png", "pdf", "dot")
INSTALL = "sudo apt install graphviz"

FILL = {"cruise": "#dbe6f4", "fleet": "#dbe6f4", "environment": "#dcefdc", "platform": "#e9eef6",
        "subsystem": "#f2f2f2", "component": "#ffffff"}
VARIANT_FILL, VARIANT_LINE = "#fff1c7", "#c8900a"
GREY = "#8c8c8c"
ENVIRONMENT_LINE = "#3c8c3c"
TOPSIDE_LINE = "#5a6e8c"
MOOS_LINK_LINE = "#8a5aa8"
ACOMMS_LINE = "#2f6fb0"
VALUE_WIDTH = 40
# a concept's own layers; parameters set by any later one are drawn
OWN_LAYERS = {"cruise": ("default", "cruise"), "fleet": ("default", "fleet"),
              "environment": ("default",), "platform": ("default", "platform"),
              "subsystem": ("default",), "component": ("default",)}
KEY_PARAMS = {"cruise": ("datum", "warp"), "platform": ("type", "modem_id")}


def _quote(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def _attrs(attrs: dict[str, Any]) -> str:
    parts = []
    for key, value in attrs.items():
        if value is None:
            continue
        if key == "label" and isinstance(value, _Html):
            parts.append(f"label=<{value.text}>")
        else:
            parts.append(f"{key}={_quote(str(value))}")
    return f" [{', '.join(parts)}]" if parts else ""


class _Html:
    def __init__(self, text: str):
        self.text = text


def _label(title: str, lines: Sequence[str] = (), small: Sequence[str] = ()) -> _Html:
    out = f"<b>{html.escape(title)}</b>"
    for line in lines:
        out += f'<br/><font point-size="9">{html.escape(line)}</font>'
    if small:
        out += '<br/><font point-size="8" color="#505050">' + "".join(
            f'{html.escape(line)}<br align="left"/>' for line in small) + "</font>"
    return _Html(out)


def _value(value: Any) -> str:
    if isinstance(value, str) and "\n" in value:
        value = value.splitlines()[0] + " ..."
    text = yaml.safe_dump([value], default_flow_style=True, width=1 << 16).strip()[1:-1]
    return text if len(text) <= VALUE_WIDTH else text[:VALUE_WIDTH - 3] + "..."


def _flat_defaults(params: Params, kinds: Sequence[str]) -> dict[str, Any]:
    defaults = Params(params.owner)
    for layer in params.layers():
        if layer.kind in kinds:
            defaults.add(layer.kind, layer.source, layer.values, dotted=True)
    return defaults.flat()


class _Drawing:
    def __init__(self, mission: Mission, depth: str, params: str, explain: bool,
                 baseline: Optional[Mission]):
        if depth not in DEPTHS:
            raise MissionError(f"depth must be one of {', '.join(DEPTHS)}, not {depth!r}")
        if params not in PARAMS:
            raise MissionError(f"params must be one of {', '.join(PARAMS)}, not {params!r}")
        self.mission = mission
        self.depth = DEPTHS.index(depth)
        self.params = params
        self.explain = explain
        self.added = set(mission.nodes) - set(baseline.nodes) if baseline is not None else set()
        self.lines: list[str] = []
        self.indent = 1
        self.drawn: set[str] = set()

    def out(self, text: str) -> None:
        self.lines.append("  " * self.indent + text)

    def node(self, key: str, **attrs: Any) -> None:
        self.drawn.add(key)
        self.out(_quote(key) + _attrs(attrs) + ";")

    def edge(self, a: str, b: str, **attrs: Any) -> None:
        self.out(f"{_quote(a)} -> {_quote(b)}{_attrs(attrs)};")

    def cluster(self, key: str, **attrs: Any) -> None:
        self.out(f"subgraph {_quote('cluster_' + key)} {{")
        self.indent += 1
        for k, v in attrs.items():
            self.out(f"{k}={_quote(str(v))};")

    def end(self) -> None:
        self.indent -= 1
        self.out("}")

    # labels and styles

    def variant_of(self, key: str) -> Optional[str]:
        """How a variant changed this concept: put it in place of another, or added it."""
        origin = self.mission.origins[key]
        if origin.replaced is not None:
            name = variant_name(origin.cls) if is_variant(origin.cls) else self.mission.variant
            return f"{origin.replaced.__name__} \u2192 {origin.cls.__name__} ({name})"
        parent = key.rsplit(".", 2)[0] if "." in key else None
        if key in self.added and parent not in self.added:
            return f"added by {self.mission.variant}"
        return None

    def mode_only(self, key: str) -> Optional[str]:
        concept, origin = self.mission.nodes[key], self.mission.origins[key]
        if concept.kind == "subsystem":
            return getattr(origin.ref.entry, "_spec_mode", None) if origin.ref else None
        if concept.kind == "component":
            cls = type(concept)
            if cls.sim_only or (origin.listed or "").endswith(".sim_components"):
                return "sim"
            if cls.run_only or (origin.listed or "").endswith(".run_components"):
                return "run"
            if (origin.listed or "").endswith(".replay_components"):
                return "replay"
        return None

    def parameters(self, key: str) -> list[str]:
        """`all` the parameters, or the key ones and those changed from the concept's own classes."""
        concept = self.mission.nodes[key]
        if self.params == "none":
            return []
        flat = self.mission.params[key].flat()
        if self.params == "all":
            shown = list(flat)
        else:
            own = _flat_defaults(self.mission.params[key], OWN_LAYERS[concept.kind])
            keys = KEY_PARAMS.get(concept.kind, ())
            shown = [k for k, v in flat.items()
                     if (k.split(".")[0] in keys and v is not None)
                     or (k not in own or own[k] != v) and k.split(".")[0] != "ports"]
        return [f"{k}: {_value(flat[k])}" for k in shown]

    def tooltip(self, key: str) -> str:
        lines = [key]
        if self.explain:
            m, origin = self.mission, self.mission.origins[key]
            written = applied_variant(origin.cls)
            lines.append(f"class {written.__name__}: {m.location_text(class_location(written))}")
            if origin.listed:
                lines.append(f"listed in {origin.listed}: {m.location_text(locate(origin.ref))}")
        return "\n".join(lines)

    def concept(self, key: str, extra: Sequence[str] = ()) -> None:
        concept = self.mission.nodes[key]
        cls_name = type(concept).__name__
        lines = []
        changed = self.variant_of(key)
        if changed and changed.startswith("added"):
            lines += [cls_name, changed]
        elif changed:
            lines.append(changed)
        elif concept.kind != "subsystem" or cls_name != "Subsystem":
            lines.append(cls_name)
        mode = self.mode_only(key)
        if mode:
            lines.append(f"{mode} only")
        attrs: dict[str, Any] = {"label": _label(concept.name, lines, list(extra) + self.parameters(key)),
                                 "fillcolor": FILL[concept.kind], "tooltip": self.tooltip(key)}
        if changed:
            attrs.update(fillcolor=VARIANT_FILL, color=VARIANT_LINE, penwidth="2")
        if mode:
            attrs["style"] = "rounded,filled,dashed"
        self.node(key, **attrs)

    # the tree

    def draw(self, selection: Sequence[tuple[Any, Any]]) -> str:
        m = self.mission
        title = " ".join(p for p in (m.name, m.variant) if p) + f" ({m.mode})"
        self.lines = [f"digraph {_quote(m.name)} {{"]
        self.out(f"graph [label={_quote(title)}, labelloc=t, fontname=Helvetica, fontsize=14, "
                 "rankdir=LR, nodesep=0.12, ranksep=0.35];")
        self.out('node [shape=box, style="rounded,filled", fontname=Helvetica, fontsize=11, '
                 'color="#606060", margin="0.08,0.03"];')
        self.out('edge [color="#606060", arrowsize=0.6, fontname=Helvetica, fontsize=9];')
        self.concept("cruise")
        self.concept("fleet")
        self.edge("cruise", "fleet")
        if m.environment is not None:
            self.concept("environment")
            self.edge("cruise", "environment")
        subsystems: dict[str, list[Any]] = {}
        for platform, subsystem in selection:
            subsystems.setdefault(platform.path, []).append(subsystem)
        for platform in m.platforms:
            if platform.path in subsystems:
                self.platform(platform, subsystems[platform.path])
        self.environment_edges()
        self.topside_edges()
        self.moos_link_edges()
        self.acomms_edges()
        self.indent = 0
        self.out("}")
        return "\n".join(self.lines) + "\n"

    def platform(self, platform: Any, subsystems: Sequence[Any]) -> None:
        self.cluster(platform.path, style="rounded", color="#7d8fae", label="")
        self.concept(platform.path)
        if self.depth >= DEPTHS.index("subsystem"):
            # left to right, Graphviz stacks a cluster's children bottom up
            for s in reversed(subsystems):
                self.subsystem(s)
                self.edge(platform.path, s.path)
        self.end()
        self.edge("fleet", platform.path)

    def subsystem(self, subsystem: Any) -> None:
        style = "rounded,filled,dashed" if self.mode_only(subsystem.path) else "rounded,filled"
        self.cluster(subsystem.path, style=style, fillcolor="#fafafa", color="#b4b4b4", label="")
        ports = [f"port {name}: {port}" for name, port in subsystem.allocated_ports.items()]
        self.concept(subsystem.path, ports if self.params != "none" else [])
        if self.depth >= DEPTHS.index("component"):
            for where, ref in reversed(self.mission.left_out):
                if where == subsystem.path:
                    key = f"{subsystem.path}.optional.{ref}"
                    self.node(key, label=_label(ref, ["optional, left out"],
                                                ["no active toolbox defines it"]),
                              style="rounded,filled,dashed", fillcolor="#f4f4f4", color=GREY,
                              fontcolor=GREY, tooltip=f"optional({ref!r}) in {subsystem.path}")
                    self.edge(subsystem.path, key, style="dashed", color=GREY)
            for c in reversed(subsystem.components):
                self.component(c)
                self.edge(subsystem.path, c.path)
        self.end()

    def component(self, component: Component) -> None:
        self.concept(component.path)
        if self.depth >= DEPTHS.index("process"):
            for p in reversed(component.active_processes()):
                key = f"{component.path}.process.{p.name}"
                self.node(key, label=p.name, shape="plain", style="", fontsize="10",
                          tooltip=p.command)
                self.edge(component.path, key, arrowhead="none", color="#a0a0a0")

    # relations

    def anchor(self, key: str) -> str:
        """`key`, or the nearest of its ancestors that is drawn; a platform that is not drawn gets
        a grey stub node."""
        while key not in self.drawn:
            parts = key.split(".")
            if len(parts) <= 2:
                stub = f"{key} (not shown)"
                if stub not in self.drawn:
                    self.node(stub, label=parts[-1], style="rounded,dashed", color=GREY,
                              fontcolor=GREY, tooltip=key)
                return stub
            key = ".".join(parts[:-2])
        return key

    def relation(self, a: str, b: str, ranked: bool = False, **attrs: Any) -> None:
        """An edge between two drawn things, left out when neither end is drawn. Graphviz 2.4x
        cannot lay out some graphs with several unconstrained edges between clusters, so an edge
        between two nodes of the same rank (`ranked`) is held to it instead."""
        if not (self._shown(a) or self._shown(b)):
            return
        a, b = self.anchor(a), self.anchor(b)
        if a != b:
            self.edge(a, b, **({"weight": "0", "minlen": "0"} if ranked else {"constraint": "false"}),
                      **attrs)

    def _shown(self, key: str) -> bool:
        return any(key == d or key.startswith(d + ".") for d in self.drawn if d.startswith("platform."))

    def environment_edges(self) -> None:
        m = self.mission
        if m.environment is None:
            return
        env_classes = set(type(m.environment).__mro__)
        joined: dict[str, list[str]] = {}
        for p in m.platforms:
            for s in p.resolved_subsystems:
                for c in s.components:
                    ref = m.origins[c.path].ref
                    if ref is not None and ref.cls in env_classes:
                        joined.setdefault(s.path, []).append(c.name)
        for path, names in joined.items():
            if self._shown(path):
                self.edge("environment", self.anchor(path), label=", ".join(names), style="dashed",
                          color=ENVIRONMENT_LINE, fontcolor=ENVIRONMENT_LINE, constraint="false")

    def topside_edges(self) -> None:
        for p in self.mission.platforms:
            topside = p.params.get("topside")
            if topside is not None:
                self.relation(p.path, f"platform.{topside}", label="topside", style="dashed",
                              color=TOPSIDE_LINE, fontcolor=TOPSIDE_LINE)

    def components_of(self, ref: str) -> Iterable[Component]:
        cls = self.mission.registry.find(ref)
        if cls is None:
            return []
        return [c for p in self.mission.platforms for s in p.resolved_subsystems for c in s.components
                if isinstance(c, cls)]

    def moos_link_edges(self) -> None:
        for c in self.components_of("component/moos_link"):
            remote = f"{c.platform.path}.subsystem.{c.params['remote']}"
            self.relation(remote, c.subsystem.path, ranked=True,
                          label=f"{c.name}: {len(c.params['inputs'])} in, {len(c.params['outputs'])} out",
                          dir="both", color=MOOS_LINK_LINE, fontcolor=MOOS_LINK_LINE)

    def acomms_edges(self) -> None:
        """One edge between each pair of modems that share a slot of the cycle, both ways when each
        sends to the other."""
        components = list(self.components_of("component/acomms"))
        if not components:
            return
        by_modem = {c.platform.params.get("modem_id"): c for c in components}
        pairs: dict[frozenset[str], list[tuple[str, str]]] = {}
        for i, slot in enumerate(components[0].derived().get("slots", []), 1):
            src, dest = slot.get("src"), slot.get("dest", -1)
            sender = by_modem[src].path if src in by_modem else f"modem {src}"
            name = by_modem[src].platform.name if src in by_modem else f"modem {src}"
            if dest == -1:
                receivers, to = [c.path for c in by_modem.values() if c.path != sender], "all"
            elif dest in by_modem:
                receivers, to = [by_modem[dest].path], by_modem[dest].platform.name
            else:
                receivers, to = [f"modem {dest}"], f"modem {dest}"
            text = f"slot {i}: {name} \u2192 {to}, rate {slot.get('rate')}, {slot.get('seconds')} s"
            for receiver in receivers:
                pairs.setdefault(frozenset((sender, receiver)), []).append((sender, text))
        for pair, slots in pairs.items():
            senders = list(dict.fromkeys(sender for sender, _ in slots))
            a = senders[0]
            if len(pair) < 2:
                continue
            (b,) = pair - {a}
            if not (self._shown(a) or self._shown(b)):
                continue
            for key in (a, b):
                if key.startswith("modem ") and key not in self.drawn:
                    self.node(key, style="rounded,dashed", color=ACOMMS_LINE, fontcolor=ACOMMS_LINE)
            self.relation(a, b, label="\n".join(text for _, text in slots), style="dotted",
                          penwidth="1.5", color=ACOMMS_LINE, fontcolor=ACOMMS_LINE,
                          dir="both" if len(senders) > 1 else None)


def to_dot(mission: Mission, platforms: Sequence[str] = (), subsystems: Sequence[str] = (),
           depth: str = "process", params: str = "key", explain: bool = False,
           baseline: Optional[Mission] = None) -> str:
    """The DOT text for `mission`, limited to the selected platforms and subsystems, drawn down to
    `depth`. `baseline`, the mission without its variant, marks what the variant added."""
    selection = [(s.platform, s.subsystem) for s in select(mission, platforms, subsystems)]
    return _Drawing(mission, depth, params, explain, baseline).draw(selection)


def output_format(path: Path) -> str:
    fmt = path.suffix[1:].lower()
    if fmt not in FORMATS:
        raise MissionError(f"cannot tell the format of {path}: give it one of the extensions "
                           + ", ".join(f".{f}" for f in FORMATS))
    return fmt


def write(text: str, output: Path, dot: Optional[str] = None) -> tuple[list[Path], bool]:
    """Writes `text` beside `output` as .dot and renders `output` with `dot` (found on PATH unless
    given). Returns the files written and whether `output` itself was made."""
    fmt = output_format(output)
    dot_file = output if fmt == "dot" else output.with_suffix(".dot")
    dot_file.parent.mkdir(parents=True, exist_ok=True)
    dot_file.write_text(text, encoding="utf-8")
    if fmt == "dot":
        return [dot_file], True
    dot = dot or shutil.which("dot")
    if dot is None:
        return [dot_file], False
    result = subprocess.run([dot, f"-T{fmt}", "-o", str(output), str(dot_file)],
                            capture_output=True, text=True)
    if result.returncode != 0:
        raise MissionError(f"dot could not render {dot_file}: {result.stderr.strip()}")
    return [output, dot_file], True
