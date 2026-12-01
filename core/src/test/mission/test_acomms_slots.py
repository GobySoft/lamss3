# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""The acomms component derives its MAC cycle from the fleet: one slot per platform with acomms, in
fleet order, a platform with a `topside` sending to it and any other broadcasting. The cruise sets
the slots' length and each platform type's rate, or lists the slots itself.

The fleet here (a ship and two subs, written into a temporary `extra` toolbox) uses core's real
acomms component, so these tests cover what `pAcommsHandler.moos.j2` renders from."""

import textwrap
from pathlib import Path

import pytest

from lamss.mission import MissionError, Registry, Toolbox, resolve

ROOT = Path(__file__).resolve().parents[4]

EXTRA = {
    "platform/topside/ship/ship.py": """
        from missions.component.acomms.udp import UdpAcomms
        from missions.platform.topside import Topside
        class Ship(Topside):
            params = {"modem_id": 1}
            components = Topside.components + [UdpAcomms]
        """,
    "platform/auv/sub/sub.py": """
        from missions.component.acomms.udp import UdpAcomms
        from missions.platform.auv import Auv
        class Sub(Auv):
            params = {"modem_id": 4}
            components = Auv.components + [UdpAcomms]
        """,
    "fleet/pair/pair.py": """
        from lamss.mission import Fleet
        from missions.platform.topside.ship import Ship
        from missions.platform.auv.sub import Sub
        class Pair(Fleet):
            platforms = [Ship, Sub(topside="ship"), Sub("sub2", modem_id=3, topside="ship")]
        """,
    "cruise/trial/trial.py": """
        from lamss.mission import Cruise
        class Trial(Cruise):
            fleet = "pair"
            params = {"acomms": {"messages": [], "slot": {"seconds": 12, "rate": {"auv": 1}}}}
        """,
}


@pytest.fixture
def registry(tmp_path):
    def make(extra=None):
        for rel, text in {**EXTRA, **(extra or {})}.items():
            path = tmp_path / "extra" / "missions" / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(textwrap.dedent(text))
        return Registry([Toolbox("core", ROOT / "core" / "missions"),
                         Toolbox("extra", tmp_path / "extra" / "missions")]).load()
    return make


def slots(mission, platform="ship"):
    main = mission.to_dict()["platform"][platform]["subsystem"]["main"]
    return main["component"]["acomms"]["slots"]


def test_one_slot_per_platform_in_fleet_order(registry):
    assert slots(resolve(registry(), "trial")) == [
        {"src": 1, "dest": -1, "rate": 0, "seconds": 12},
        {"src": 4, "dest": 1, "rate": 1, "seconds": 12},
        {"src": 3, "dest": 1, "rate": 1, "seconds": 12}]


def test_every_platform_derives_the_same_cycle(registry):
    m = resolve(registry(), "trial")
    assert slots(m, "ship") == slots(m, "sub") == slots(m, "sub2")


def test_the_cruise_sets_length_and_rates(registry):
    m = resolve(registry(), "trial", sets=["cruise.acomms.slot.seconds=6",
                                           "cruise.acomms.slot.rate.auv=2"])
    assert [(s["seconds"], s["rate"]) for s in slots(m)] == [(6, 0), (6, 2), (6, 2)]


def test_listed_slots_replace_the_derived_ones(registry):
    listed = [{"src": 4, "dest": 1, "rate": 1, "seconds": 30}]
    m = resolve(registry({"cruise/trial/trial.py": f"""
        from lamss.mission import Cruise
        class Trial(Cruise):
            fleet = "pair"
            params = {{"acomms": {{"messages": [], "slots": {listed!r}}}}}
        """}), "trial")
    assert slots(m) == listed


def test_a_topside_without_acomms_is_an_error(registry):
    with pytest.raises(MissionError, match="sub sends to its topside 'topside', which has no acomms"):
        resolve(registry({"fleet/pair/pair.py": """
            from lamss.mission import Fleet
            from missions.platform.topside import Topside
            from missions.platform.auv.sub import Sub
            class Pair(Fleet):
                platforms = [Topside, Sub(topside="topside")]
            """}), "trial").to_dict()
