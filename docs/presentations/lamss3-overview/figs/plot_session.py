# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Draws an ICEX20 session's tracking range from the topside's converted log, as goby_log_tool
prints it (DEBUG_TEXT): the buoys, the camp, the vehicle's own navigation and the tracker's fixes.

    plot_session.py <sea_dragon.txt> <out.png> <title>
"""
import re
import sys
from datetime import datetime, timezone

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

ORANGE, BLUE, INK, GREY, MUTED = "#e34c2c", "#45a0d0", "#1f1d1c", "#a8a9a9", "#6b6a69"
NODE_STATUS = "goby::middleware::frontseat::node_status"
NUM = r"(-?[0-9.]+(?:e[-+]?\d+)?)"


def logged_at(text):
    text = text if "." in text else text + ".0"
    return datetime.strptime(text, "%Y-%b-%d %H:%M:%S.%f").replace(tzinfo=timezone.utc)


def read(path):
    nodes, fixes = {}, []
    for line in open(path, errors="replace"):
        parts = line.split(" | ", 4)
        if len(parts) != 5 or parts[1].strip() != NODE_STATUS:
            continue
        text = parts[4]
        name = re.search(r'name: "([^"]*)"', text).group(1)
        position = re.search(rf"local_fix {{ x: {NUM} y: {NUM}", text)
        if not position:
            continue
        x, y = float(position.group(1)), float(position.group(2))
        if name.startswith("veh4_track"):
            fixes.append((x, y))
        else:
            sent = float(re.search(rf"time: {NUM}", text).group(1))
            nodes.setdefault(name, []).append((sent, x, y, logged_at(parts[3].strip())))
    # acomms delivers statuses late and repeated
    return {k: sorted({p[0]: p for p in v}.values()) for k, v in nodes.items()}, fixes


def main(path, out, title):
    nodes, fixes = read(path)
    plt.rcParams.update({"font.family": "serif",
                         "font.serif": ["Gentium Basic", "Gentium Plus", "DejaVu Serif"], "font.size": 14})
    fig, ax = plt.subplots(figsize=(11, 5.4))
    ax.set_aspect("equal")
    ax.grid(color="#e6e5e4", lw=0.8)
    for spine in ax.spines.values():
        spine.set_color(GREY)
    ax.tick_params(colors=MUTED)
    ax.set_xlabel("east of the datum (m)", color=MUTED)
    ax.set_ylabel("north of the datum (m)", color=MUTED)

    vehicle = nodes["macrura"]
    ax.plot([p[1] for p in vehicle], [p[2] for p in vehicle], color=ORANGE, lw=2.2, zorder=3,
            label="Macrura's own navigation\n(LAMSS_STATUS over acomms)")
    ax.plot([f[0] for f in fixes], [f[1] for f in fixes], "o", color=BLUE, ms=4.5, mec="white", mew=0.6,
            alpha=0.85, zorder=2, label=f"tracker fixes from the\nbuoys' receptions ({len(fixes)})")
    for name in ("h1", "h2", "h3", "h4"):
        if name in nodes:
            _, x, y, _ = nodes[name][-1]
            ax.plot(x, y, "^", color=INK, ms=10, mec="white", mew=1.5, zorder=4)
            ax.annotate(name, (x, y), xytext=(9, 4), textcoords="offset points", color=INK)
    camp = nodes["sea_dragon"]
    ax.plot(camp[-1][1], camp[-1][2], "s", color=INK, ms=10, mec="white", mew=1.5, zorder=4)
    ax.annotate("camp", (camp[-1][1], camp[-1][2]), xytext=(-46, -24), textcoords="offset points", color=INK)
    ax.set_xlim(-1900, 2700)
    ax.set_ylim(-1650, 1900)
    ax.legend(loc="upper left", bbox_to_anchor=(1.02, 1.0), frameon=False, labelcolor=INK, fontsize=13)

    start, end = camp[0][3], camp[-1][3]
    end_format = "%H:%M" if start.date() == end.date() else "%d %b %H:%M"
    ax.set_title(f"{title}, {start:%d %b %Y %H:%M}–{end.strftime(end_format)} UTC", color=INK, loc="left",
                 fontsize=15)
    fig.tight_layout()
    fig.savefig(out, dpi=150, bbox_inches="tight", pad_inches=0.1)


if __name__ == "__main__":
    main(*sys.argv[1:4])
