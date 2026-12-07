# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: LGPL-3.0-or-later
"""lamss.mission: generates and runs lamss3 missions from Python concept classes.

See core/src/doc/plan/claude/06-missions-framework.md.
"""

from .concept import (Component, Concept, Cruise, Environment, Fleet, Platform, Plug, Process,
                      Subsystem, by_mode, optional, remove, replace)
from .errors import MissionError, VariantConflict
from .recording import RecordedNode, Recording
from .registry import Registry, Toolbox
from .resolve import Mission, resolve
from .variant import variant

__all__ = [
    "Component", "Concept", "Cruise", "Environment", "Fleet", "Mission", "MissionError", "Platform",
    "Plug", "Process", "RecordedNode", "Recording", "Registry", "Subsystem", "Toolbox",
    "VariantConflict", "by_mode", "optional", "remove", "replace", "resolve", "variant",
]
