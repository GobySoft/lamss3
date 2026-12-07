# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

from lamss.docs.tree import presentation_sources


def test_only_the_presentations_readme_is_staged(tmp_path):
    """The decks' Marp sources, figures and theme are not MkDocs pages; links to them from the
    README go to GitHub because they are not staged."""
    docs = tmp_path / "docs"
    for page in ["index.md", "presentations/README.md", "presentations/deck.mk",
                 "presentations/theme/lamss.css", "presentations/overview/slides.md",
                 "presentations/overview/figs/map.png"]:
        (docs / page).parent.mkdir(parents=True, exist_ok=True)
        (docs / page).write_text("x\n")
    assert presentation_sources(docs) == {"presentations/deck.mk", "presentations/theme/lamss.css",
                                          "presentations/overview/slides.md",
                                          "presentations/overview/figs/map.png"}


def test_a_tree_without_presentations_skips_nothing(tmp_path):
    assert presentation_sources(tmp_path / "docs") == set()
