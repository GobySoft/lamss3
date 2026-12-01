# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

from lamss.docs import overview


def toolbox(root, name, requires=""):
    (root / name).mkdir()
    (root / name / "CMakeLists.txt").write_text(
        f"lamss_toolbox(NAME {name}{' REQUIRES ' + requires if requires else ''})\n")


def test_the_graph_points_at_what_a_toolbox_requires(tmp_path):
    """sonar's core requirement is implied by autonomy, so only sonar --> autonomy is drawn; a
    toolbox outside the site (icex) is left out, and one with no edges still appears."""
    toolbox(tmp_path, "core")
    toolbox(tmp_path, "autonomy", "core")
    toolbox(tmp_path, "sonar", "core autonomy icex")
    toolbox(tmp_path, "lonely")
    graph = overview.toolbox_graph(tmp_path, ["core", "autonomy", "sonar", "lonely"])
    assert graph.splitlines() == ["```mermaid", "flowchart RL", "  autonomy --> core",
                                  "  sonar --> autonomy", "  lonely", "```"]
