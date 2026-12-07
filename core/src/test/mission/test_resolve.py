# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Resolving a cruise: tree shape, parameter precedence, variants, --set and validation."""

import pytest

from lamss.mission import Component, MissionError, Plug, Process, resolve
from lamss.mission.concept import plug_process


def test_tree_shape(tree):
    m = resolve(tree(), "trial")
    assert m.name == "trial"
    assert [p.name for p in m.platforms] == ["topside", "glider"]
    glider = m.platform("glider")
    assert [s.name for s in glider.resolved_subsystems] == ["main"]
    assert [c.name for c in glider.resolved_subsystems[0].components] == [
        "interprocess", "logging", "health", "sim_only_thing"]
    assert m.environment.name == "flat"


def test_precedence_component_platform_fleet_cruise_variant_set(tree):
    registry = tree()
    m = resolve(registry, "trial")
    d = m.to_dict()
    glider = d["platform"]["glider"]
    assert glider["max_depth"] == 200            # Glider over Auv (MRO)
    assert glider["speed"] == 0.5                # cruise override over fleet spec over platform
    assert glider["modem_id"] == 2               # fleet spec
    assert glider["subsystem"]["main"]["component"]["logging"]["level"] == "DEBUG"  # fleet overrides
    assert d["platform"]["topside"]["subsystem"]["main"]["component"]["logging"]["level"] == "WARN"

    m = resolve(registry, "trial", "fast")
    assert m.to_dict()["platform"]["glider"]["speed"] == 2.0  # variant over cruise
    assert m.to_dict()["cruise"]["warp"] == 10

    m = resolve(registry, "trial", "fast", sets=["platform.glider.speed=3", "warp=20"])
    assert m.to_dict()["platform"]["glider"]["speed"] == 3   # --set over everything
    assert m.to_dict()["cruise"]["warp"] == 20                # bare keys are cruise parameters


def test_platform_variant_params_beat_cruise_overrides(tree):
    m = resolve(tree({"extra/missions/cruise/trial/trial.py": """
        class Trial(Cruise):
            fleet = "pair"
            overrides = {"platform.glider.max_depth": 300}
        """}), "trial", "deep")
    assert m.platform("glider").params["max_depth"] == 1000


def test_platform_overrides_are_relative_to_each_platform(tree):
    registry = tree({"extra/missions/platform/auv/glider/glider_nav.py": """
        from missions.platform.auv.glider import Glider
        from missions.component.health import Health
        from missions.component.interprocess import Interprocess
        @variant("nav")
        class GliderNav(Glider):
            subsystems = Glider.subsystems + [Subsystem("nav_sim", [Interprocess, Health], mode="sim")]
            overrides = {"subsystem.main.component.logging.level": "TRACE",
                         "subsystem.nav_sim.component.health.interval": 5}
        """})
    m = resolve(registry, "trial", "nav")
    glider = m.to_dict()["platform"]["glider"]
    assert glider["subsystem"]["main"]["component"]["logging"]["level"] == "TRACE"  # over fleet overrides
    assert glider["subsystem"]["nav_sim"]["component"]["health"]["interval"] == 5
    _, layers = m.explain("platform.glider.subsystem.main.component.logging.level")
    assert (layers[-1].kind, layers[-1].source, layers[-1].wins) == ("variant", "GliderNav.overrides", True)

    run = resolve(registry, "trial", "nav", mode="run")
    assert "nav_sim" not in run.to_dict()["platform"]["glider"]["subsystem"]


def test_explain_names_every_layer(tree):
    m = resolve(tree(), "trial", "fast", sets=["platform.glider.speed=3"])
    value, layers = m.explain("platform.glider.speed")
    assert value == 3
    assert [(e.kind, e.source) for e in layers] == [
        ("platform", "Auv.params"), ("platform", "Glider.params"), ("fleet", "Pair.platforms"),
        ("cruise", "Trial.overrides"), ("variant", "TrialFast.overrides"),
        ("set", "--set platform.glider.speed")]
    assert [e.wins for e in layers] == [False] * 5 + [True]


def test_explain_unknown_key(tree):
    m = resolve(tree(), "trial")
    with pytest.raises(MissionError, match="has no value 'max_dept'"):
        m.explain("platform.glider.max_dept")
    with pytest.raises(MissionError, match="names nothing"):
        m.explain("platform.nope.max_depth")


def test_set_of_unknown_parameter_is_an_error(tree):
    with pytest.raises(MissionError, match="sets 'max_dept'.*known:.*max_depth"):
        resolve(tree(), "trial", sets=["platform.glider.max_dept=3"])


def test_set_values_are_yaml(tree):
    m = resolve(tree(), "trial", sets=["cruise.datum={lat: 1, lon: 2}", "platform.topside.type=ship"])
    assert m.cruise.params["datum"] == {"lat": 1, "lon": 2}
    assert m.platform("topside").params["type"] == "ship"


def test_variant_removes_a_component(tree):
    m = resolve(tree(), "trial", "quiet")
    assert "health" not in [c.name for c in m.platform("glider").resolved_subsystems[0].components]


def test_combined_variant(tree):
    m = resolve(tree(), "trial", "deep_quiet")
    glider = m.platform("glider")
    assert glider.params["max_depth"] == 1000
    comps = {c.name: c for c in glider.resolved_subsystems[0].components}
    assert list(comps) == ["interprocess", "logging", "sim_only_thing", "acomms"]
    assert comps["acomms"].params == {"driver": "udp", "port": 12000}
    assert type(glider).__name__ == "GliderDeepQuiet"


def test_component_named_after_its_role(tree):
    m = resolve(tree(), "trial", "acomms")
    assert "acomms" in m.to_dict()["platform"]["glider"]["subsystem"]["main"]["component"]


def test_unknown_or_inapplicable_variant(tree):
    with pytest.raises(MissionError, match="no variant named 'nope'"):
        resolve(tree(), "trial", "nope")
    registry = tree({"extra/missions/fleet/pair/pair.py": """
        from missions.platform.topside import Topside
        class Pair(Fleet):
            platforms = [Topside]
        """})
    with pytest.raises(MissionError, match="variant 'deep' does not apply to cruise trial"):
        resolve(registry, "trial", "deep")


def test_variant_with_a_half_for_another_fleet_is_refused(tree):
    registry = tree({
        "extra/missions/fleet/other/other.py": """
            from missions.platform.auv.glider import Glider
            class Other(Fleet):
                platforms = [Glider]
            """,
        "extra/missions/fleet/other/other_nav.py": """
            from missions.fleet.other import Other
            @variant("nav")
            class OtherNav(Other):
                overrides = {"platform.glider.speed": 1.0}
            """,
        "extra/missions/platform/auv/glider/glider_nav.py": """
            from missions.platform.auv.glider import Glider
            @variant("nav")
            class GliderNav(Glider):
                params = {"max_depth": 300}
            """})
    with pytest.raises(MissionError, match="only partly applies to cruise trial: it changes fleet Other "
                                           "but not this cruise's fleet"):
        resolve(registry, "trial", "nav")


def test_variant_changing_a_platform_type_must_change_every_platform_of_it(tree):
    registry = tree({
        "extra/missions/platform/topside/ship/ship.py": """
            from missions.platform.topside import Topside
            class Ship(Topside):
                pass
            """,
        "extra/missions/platform/topside/ship/ship_radio.py": """
            from missions.platform.topside.ship import Ship
            @variant("radio")
            class ShipRadio(Ship):
                params = {"radio": True}
            """,
        "extra/missions/platform/auv/glider/glider_radio.py": """
            from missions.platform.auv.glider import Glider
            @variant("radio")
            class GliderRadio(Glider):
                params = {"radio": True}
            """})
    with pytest.raises(MissionError, match=r"it changes topside Ship but not topside topside \(Topside\)"):
        resolve(registry, "trial", "radio")
    assert resolve(registry, "trial", "deep").platform("glider").params["max_depth"] == 1000


# Two gliders under one base: a variant of the base applies to both, merged with each one's lists.
SUBCLASSED = {
    "extra/missions/platform/auv/glider/glider_sonar.py": """
        from missions.platform.auv.glider import Glider
        from missions.component.acomms.udp import Udp
        @variant("sonar")
        class GliderSonar(Glider):
            params = {"max_depth": 500}
            components = Glider.components + [Udp]
        """,
    "extra/missions/platform/auv/glider/slocum/slocum.py": """
        from missions.platform.auv.glider import Glider
        from missions.component.health import Health
        class Slocum(Glider):
            params = {"modem_id": 3}
            components = remove(Glider.components, Health)
        """,
    "extra/missions/platform/auv/glider/seaglider/seaglider.py": """
        from missions.platform.auv.glider import Glider
        class Seaglider(Glider):
            params = {"modem_id": 4}
        """,
    "extra/missions/platform/auv/glider/seaglider/seaglider_sonar.py": """
        from missions.platform.auv.glider.seaglider import Seaglider
        @variant("sonar")
        class SeagliderSonar(Seaglider):
            params = {"max_depth": 700}
        """,
    "extra/missions/fleet/pair/pair.py": """
        from missions.platform.topside import Topside
        from missions.platform.auv.glider.slocum import Slocum
        from missions.platform.auv.glider.seaglider import Seaglider
        class Pair(Fleet):
            platforms = [Topside, Slocum, Seaglider]
        """,
    "extra/missions/cruise/trial/trial.py": """
        class Trial(Cruise):
            fleet = "pair"
            environment = "flat"
        """,
}


def test_variant_of_a_base_applies_to_its_subclasses(tree):
    m = resolve(tree(SUBCLASSED), "trial", "sonar")
    slocum, seaglider = m.platform("slocum"), m.platform("seaglider")
    assert type(slocum).__name__ == "SlocumSonar"
    # Slocum's removal of health and GliderSonar's udp both apply
    assert [c.name for c in slocum.resolved_subsystems[0].components] == [
        "interprocess", "logging", "sim_only_thing", "acomms"]
    assert slocum.params["max_depth"] == 500 and slocum.params["modem_id"] == 3
    # Seaglider's own variant wins over its base's
    assert type(seaglider).__name__ == "SeagliderSonar"
    assert seaglider.params["max_depth"] == 700
    assert "acomms" not in [c.name for c in seaglider.resolved_subsystems[0].components]

    _, layers = m.explain("platform.slocum.max_depth")
    assert (layers[-1].kind, layers[-1].source, layers[-1].wins) == ("variant", "GliderSonar.params", True)
    explained = m.explain("platform.slocum")[1]
    assert any("SlocumSonar (GliderSonar applied) replaces Slocum (variant sonar)" in e.source
               for e in explained)


def test_variant_of_a_base_that_conflicts_with_a_subclass_is_refused(tree):
    registry = tree({**SUBCLASSED, "extra/missions/platform/auv/glider/slocum/slocum.py": """
        from missions.platform.auv.glider import Glider
        from missions.component.acomms.udp import Udp
        class Slocum(Glider):
            components = Glider.components + [Udp(port=1)]
        """})
    with pytest.raises(MissionError, match="GliderSonar .sonar. of Glider conflicts with Slocum; give "
                                           "Slocum a sonar variant of its own"):
        resolve(registry, "trial", "sonar")


def test_environment_half_of_a_variant_is_not_required_in_run_mode(tree):
    registry = tree({
        "extra/missions/environment/flat/flat_deep.py": """
            from missions.environment.flat import Flat
            @variant("deep")
            class FlatDeep(Flat):
                params = {"depth": 500}
            """})
    assert resolve(registry, "trial", "deep", mode="run").platform("glider").params["max_depth"] == 1000


def test_run_mode_drops_sim_only_and_environment(tree):
    m = resolve(tree(), "trial", mode="run")
    assert m.environment is None
    assert "sim_only_thing" not in [c.name for c in m.platform("glider").resolved_subsystems[0].components]


def test_environment_platform_components_join_main_of_that_platform_type(tree):
    registry = tree({"core/missions/environment/flat/flat.py": """
        from missions.component.sim_only_thing import SimOnlyThing
        class Flat(Environment):
            params = {"depth": 50}
            platform_components = {"auv": [SimOnlyThing]}
        """, "extra/missions/platform/auv/glider/glider.py": """
        from missions.platform.auv import Auv
        from missions.component.health import Health
        class Glider(Auv):
            params = {"max_depth": 200}
            components = Auv.components + [Health]
        """})
    m = resolve(registry, "trial")
    glider = [c.name for c in m.platform("glider").resolved_subsystems[0].components]
    topside = [c.name for c in m.platform("topside").resolved_subsystems[0].components]
    assert "sim_only_thing" in glider and "sim_only_thing" not in topside
    _, layers = m.explain("platform.glider.subsystem.main.component.sim_only_thing")
    assert any(e.source == "Flat.platform_components" for e in layers)
    m = resolve(registry, "trial", mode="run")
    assert "sim_only_thing" not in [c.name for c in m.platform("glider").resolved_subsystems[0].components]


def test_environment_subsystem_components_join_subsystems_of_that_name(tree):
    registry = tree({"core/missions/environment/flat/flat.py": """
        from missions.component.svp_thing import SvpThing
        class Flat(Environment):
            params = {"depth": 50}
            subsystem_components = {"main": [SvpThing], "absent": [SvpThing]}
        """, "core/missions/component/svp_thing/svp_thing.py": """
        class SvpThing(Component):
            sim_only = True
        """})
    m = resolve(registry, "trial")
    for name in ("glider", "topside"):
        assert "svp_thing" in [c.name for c in m.platform(name).resolved_subsystems[0].components]
    _, layers = m.explain("platform.topside.subsystem.main.component.svp_thing")
    assert any(e.source == "Flat.subsystem_components" for e in layers)
    m = resolve(registry, "trial", mode="run")
    assert "svp_thing" not in [c.name for c in m.platform("topside").resolved_subsystems[0].components]


def test_optional_component_is_left_out_with_a_note(tree):
    m = resolve(tree(), "trial")
    assert any("optional component 'viewer' left out" in n for n in m.notes)


def test_optional_component_is_used_when_present(tree):
    m = resolve(tree({"extra/missions/component/viewer/viewer.py": "class Viewer(Component): pass\n"}), "trial")
    assert "viewer" in [c.name for c in m.platform("topside").resolved_subsystems[0].components]
    assert not m.notes


OPTIONAL_WITH_OVERRIDES = {"extra/missions/platform/topside/station/station.py": """
    from missions.platform.topside import Topside
    class Station(Topside):
        components = replace(Topside.components, optional("viewer"), optional("viewer", zoom=3))
    """, "extra/missions/fleet/pair/pair.py": """
    from missions.platform.auv.glider import Glider
    from missions.platform.topside.station import Station
    class Pair(Fleet):
        platforms = [Station("topside"), Glider(modem_id=2)]
    """}


def test_optional_component_takes_overrides_when_present(tree):
    m = resolve(tree({**OPTIONAL_WITH_OVERRIDES,
                      "extra/missions/component/viewer/viewer.py": "class Viewer(Component):\n    params = {'zoom': 12}\n"}),
                "trial")
    viewer = next(c for c in m.platform("topside").resolved_subsystems[0].components if c.name == "viewer")
    assert viewer.params["zoom"] == 3


def test_optional_component_with_overrides_is_left_out_when_absent(tree):
    m = resolve(tree(OPTIONAL_WITH_OVERRIDES), "trial")
    assert any("optional component 'viewer' left out" in n for n in m.notes)


def test_missing_requirement(tree):
    registry = tree({"extra/missions/platform/auv/glider/glider.py": """
        from missions.platform.auv import Auv
        from missions.component.logging import Logging
        class Glider(Auv):
            components = [Logging]
        """}, remove=[k for k in __import__("conftest").BASIC if "glider_" in k])
    with pytest.raises(MissionError, match="logging requires Interprocess"):
        resolve(registry, "trial")


def test_duplicate_modem_id(tree):
    with pytest.raises(MissionError, match="both have modem_id 2"):
        resolve(tree(), "trial", sets=["platform.topside.modem_id=2"])


def test_two_platforms_of_one_class_need_names(tree):
    files = {"extra/missions/fleet/pair/pair.py": """
        from missions.platform.auv.glider import Glider
        class Pair(Fleet):
            platforms = [Glider, Glider]
        """,
             "extra/missions/cruise/trial/trial.py": "class Trial(Cruise):\n    fleet = 'pair'\n"}
    with pytest.raises(MissionError, match="two platforms named 'glider'"):
        resolve(tree(files), "trial")


def test_named_platform_specs(tree):
    files = {"extra/missions/fleet/pair/pair.py": """
        from missions.platform.auv.glider import Glider
        class Pair(Fleet):
            platforms = [Glider("g1", modem_id=1), Glider("g2", modem_id=2)]
        """,
             "extra/missions/cruise/trial/trial.py": "class Trial(Cruise):\n    fleet = 'pair'\n"}
    m = resolve(tree(files), "trial", sets=["platform.g2.max_depth=5"])
    assert [(p.name, p.params["max_depth"]) for p in m.platforms] == [("g1", 200), ("g2", 5)]


def test_subsystems_by_mode(tree):
    files = {"extra/missions/platform/auv/glider/glider.py": """
        from missions.platform.auv import Auv
        from missions.component.interprocess import Interprocess
        class Glider(Auv):
            subsystems = Auv.subsystems + [Subsystem("frontseat_sim", [Interprocess], mode="sim", host="sim")]
        """}
    registry = tree(files, remove=[k for k in __import__("conftest").BASIC if "glider_" in k])
    sim = resolve(registry, "trial")
    assert [s.name for s in sim.platform("glider").resolved_subsystems] == ["main", "frontseat_sim"]
    assert sim.to_dict()["platform"]["glider"]["subsystem"]["frontseat_sim"]["host"] == "sim"
    run = resolve(registry, "trial", mode="run")
    assert [s.name for s in run.platform("glider").resolved_subsystems] == ["main"]


def test_derived_values_reach_the_dict(tree):
    m = resolve(tree({"extra/missions/component/depth/depth.py": """
        class Depth(Component):
            params = {"feet": 10}
            def derived(self):
                return {"meters": round(self.params["feet"] * 0.3048, 3),
                        "platform_max": self.platform.params["max_depth"]}
        """,
        "extra/missions/platform/auv/glider/glider.py": """
        from missions.platform.auv import Auv
        class Glider(Auv):
            params = {"max_depth": 200}
            components = Auv.components + ["depth"]
        """}, remove=[k for k in __import__("conftest").BASIC if "glider_" in k]), "trial")
    depth = m.to_dict()["platform"]["glider"]["subsystem"]["main"]["component"]["depth"]
    assert depth == {"name": "depth", "feet": 10, "meters": 3.048, "platform_max": 200}


def test_to_dict_is_plain_data(tree):
    import yaml
    d = resolve(tree(), "trial").to_dict()
    assert yaml.safe_load(yaml.safe_dump(d)) == d


WEB = {
    "core/missions/component/web/web.py": """
        class Web(Component):
            ports = {"web": "http", "db": None}
        """,
    "core/missions/platform/auv/auv.py": """
        from missions.component.interprocess import Interprocess
        from missions.component.logging import Logging
        from missions.component.web import Web
        class Auv(Platform):
            params = {"type": "auv", "max_depth": 100, "speed": 1.5}
            components = [Interprocess, Logging, Web]
        """,
}


def test_ports_from_named_ranges(tree):
    """A port named with a range comes from cruise.port_ranges, the others from port_base, so web
    pages stay clear of the MOOS ports."""
    ports = resolve(tree(WEB), "trial").platform("glider").resolved_subsystems[0].allocated_ports
    assert ports == {"db": 9000, "web": 50000}
    moved = resolve(tree(WEB), "trial", sets=["port_ranges.http=60000"])
    assert moved.platform("glider").resolved_subsystems[0].allocated_ports["web"] == 60000


def test_port_range_must_exist(tree):
    files = dict(WEB)
    files["core/missions/component/web/web.py"] = """
        class Web(Component):
            ports = {"web": "nope"}
        """
    with pytest.raises(MissionError, match="range 'nope', which cruise.port_ranges does not define"):
        resolve(tree(files), "trial")


def test_every_key_of_the_mission_can_be_explained(tree):
    """`keys()` lists each concept and each value `show` prints, and `explain` accounts for all of
    them, so `show --explain-all` covers the whole mission."""
    m = resolve(tree(), "trial", "deep", sets=["platform.glider.speed=3"])
    keys = m.keys()
    assert keys[:3] == ["mode", "variant", "cruise"]
    assert "platform.glider.subsystem.main.component.logging.level" in keys
    for key in keys:
        m.explain(key)


def test_explain_concepts_names_and_command(tree):
    m = resolve(tree(), "trial", "deep")
    value, layers = m.explain("platform.glider")
    assert value == "GliderDeep"
    assert [(e.kind, e.source) for e in layers][:2] == [
        ("listed", "Pair.platforms"), ("variant", "GliderDeep replaces Glider (variant deep)")]
    assert layers[-1].kind == "class" and "extra:platform/auv/glider" in layers[-1].source
    value, layers = m.explain("platform.glider.subsystem.main.component.health")
    assert value == "Health" and layers[0].source == "Glider.components"
    assert m.explain("variant") == ("deep", [m.explain("variant")[1][0]])
    assert m.explain("variant")[1][0].kind == "command"
    assert m.explain("fleet.platforms")[0] == ["topside", "glider"]
    assert m.explain("platform.glider.name")[1][0].kind == "name"


def test_explain_derived_value(tree):
    registry = tree({"core/missions/component/logging/logging.py": """
        from missions.component.interprocess import Interprocess
        class Logging(Component):
            requires = [Interprocess]
            params = {"level": "INFO", "dir": "log"}
            def derived(self):
                return {"path": self.params["dir"] + "/" + self.name}
        """})
    value, layers = resolve(registry, "trial").explain(
        "platform.glider.subsystem.main.component.logging.path")
    assert value == "log/logging"
    assert [(e.kind, e.source) for e in layers] == [("derived", "Logging.derived()")]


def test_explanations_give_file_and_line(tree):
    """Each source points at the line that sets the value: a params keyword or dict key, a list
    entry, a dotted override key, the class of a concept. Lines count the `from lamss.mission
    import *` the test tree adds to every file."""
    m = resolve(tree(), "trial", "deep")

    def where(key, kind):
        layer = [e for e in m.explain(key)[1] if e.kind == kind][-1]
        return m.location_text(layer.location)

    assert where("platform.glider.speed", "platform") == "extra/missions/platform/auv/glider/glider.py:7"
    assert where("platform.glider.modem_id", "fleet") == "extra/missions/fleet/pair/pair.py:6"
    assert where("platform.glider.subsystem.main.component.logging.level", "fleet") == \
        "extra/missions/fleet/pair/pair.py:7"
    assert where("datum.lat", "cruise").startswith("extra/missions/cruise/trial/trial.py:")
    assert where("platform.glider", "listed") == "extra/missions/fleet/pair/pair.py:6"
    assert where("platform.glider", "variant").startswith("extra/missions/platform/auv/glider/glider_deep.py:")
    assert where("warp", "cruise").startswith("lamss/mission/concept.py:")


def test_location_of_a_key_set_on_its_own_line(tmp_path, monkeypatch):
    """A params dict spread over lines gives each key's own line, and a value built in code falls
    back to the line of its assignment."""
    from lamss.mission.location import Ref, locate

    source = tmp_path / "spread_test_module.py"
    source.write_text(
        "class Spread:\n"
        "    params = dict(\n"
        "        speed=1.5,\n"
        "        datum={'lat': 0.0,\n"
        "               'lon': 0.0},\n"
        "    )\n"
        "    overrides = {k: 1 for k in ('a', 'b')}\n")
    monkeypatch.syspath_prepend(str(tmp_path))
    from spread_test_module import Spread

    assert locate(Ref(Spread, "params"), "speed") == (str(source), 3)
    assert locate(Ref(Spread, "params"), "datum.lon") == (str(source), 5)
    assert locate(Ref(Spread, "overrides", key="a")) == (str(source), 7)


def test_plugs_configure_the_processes():
    """A .moos.j2 or .pb.cfg.j2 plug runs the program it is named after; `processes` replaces one
    by name or adds a program no plug configures, and an inactive plug takes its process with it."""

    class Sonar(Component):
        plugs = ["pBeam.moos.j2", "goby_sonar.pb.cfg.j2", "pTrack.moos.j2", "pBeam.bhv.j2",
                 "cleaner.sh.j2"]
        processes = [Process("pTrack", "pTrack_wrapper {{ files.moos }}", autorestart=True),
                     Process("cleaner", "sh cleaner.sh")]

        def active_plugs(self):
            return [p for p in self.plugs if p != "pTrack.moos.j2"] if self.params["quiet"] else self.plugs

    sonar = Sonar()
    sonar.params = {"quiet": False}
    on = {p.name: p for p in sonar.active_processes()}
    assert list(on) == ["pBeam", "goby_sonar", "pTrack", "cleaner"]
    assert on["pBeam"].command == "pBeam {{ files.moos }}" and not on["pBeam"].health
    assert on["goby_sonar"].command == "goby_sonar goby_sonar.pb.cfg" and on["goby_sonar"].health
    assert on["pTrack"].autorestart is True
    sonar.params = {"quiet": True}
    assert [p.name for p in sonar.active_processes()] == ["pBeam", "goby_sonar", "cleaner"]


def test_a_plug_names_its_program_instance():
    """A Plug runs the program its template configures under its own name, which goes to the
    program as its application name."""
    assert plug_process(Plug("netsim_udp.pb.cfg.j2", "netsim_udp_b")) == Process(
        "netsim_udp_b", "netsim_udp netsim_udp_b.pb.cfg netsim_udp_b", health=True)
    assert plug_process(Plug("iRelay.moos.j2", "iRelay_b")) == Process(
        "iRelay_b", "iRelay {{ files.moos }} iRelay_b")
    assert Plug("iRelay.moos.j2", "iRelay_b").output == "iRelay_b.moos"
    with pytest.raises(MissionError, match="configures no program"):
        plug_process(Plug("notes.txt.j2", "notes_b"))


MODEM = {"extra/missions/component/acomms/modem/modem.py": """
    from missions.component.acomms import Acomms
    class Modem(Acomms):
        params = {"driver": "modem", "port": None}
    """}


def by_mode_glider(components: str) -> dict:
    return {**MODEM, "extra/missions/platform/auv/glider/glider.py": f"""
        from missions.platform.auv import Auv
        from missions.component.acomms.udp import Udp
        from missions.component.acomms.modem import Modem
        from missions.component.health import Health
        from missions.component.sim_only_thing import SimOnlyThing
        class Glider(Auv):
            params = {{"max_depth": 200, "speed": 0.3}}
            components = Auv.components + [Health, SimOnlyThing] + {components}
        """}


def acomms(mission):
    return next(c for c in mission.platform("glider").resolved_subsystems[0].components if c.name == "acomms")


def test_by_mode_picks_each_modes_component(tree):
    registry = tree(by_mode_glider('[by_mode(sim=Udp, run=Modem(port="/dev/m"))]'))
    assert type(acomms(resolve(registry, "trial"))).__name__ == "Udp"
    run = acomms(resolve(registry, "trial", mode="run"))
    assert type(run).__name__ == "Modem" and run.params["port"] == "/dev/m"


def test_by_mode_with_one_mode_leaves_the_other_out(tree):
    registry = tree(by_mode_glider("[by_mode(run=Modem)]"))
    assert "acomms" not in [c.name for c in resolve(registry, "trial").platform("glider").resolved_subsystems[0].components]
    with pytest.raises(MissionError, match="by_mode needs one of sim, run, replay"):
        tree(by_mode_glider("[by_mode()]"))


def test_replace_inside_by_mode_changes_only_that_mode(tree):
    registry = tree({**by_mode_glider("[by_mode(sim=Udp, run=Modem)]"),
                     "extra/missions/platform/auv/glider/glider_ported.py": """
        from missions.platform.auv.glider import Glider
        from missions.component.acomms.modem import Modem
        @variant("ported")
        class GliderPorted(Glider):
            components = replace(Glider.components, Modem, Modem(port="/dev/p"))
        """})
    assert type(acomms(resolve(registry, "trial", "ported"))).__name__ == "Udp"
    assert acomms(resolve(registry, "trial", "ported", mode="run")).params["port"] == "/dev/p"


def test_fleet_overrides_skip_subsystems_the_mode_leaves_out(tree):
    registry = tree({
        "extra/missions/platform/auv/glider/glider.py": """
            from missions.platform.auv import Auv
            from missions.component.interprocess import Interprocess
            from missions.component.health import Health
            from missions.component.sim_only_thing import SimOnlyThing
            class Glider(Auv):
                params = {"max_depth": 200, "speed": 0.3}
                components = Auv.components + [Health, SimOnlyThing]
                subsystems = Auv.subsystems + [Subsystem("sim", [Interprocess, Health], mode="sim")]
            """,
        "extra/missions/fleet/pair/pair.py": """
            from missions.platform.topside import Topside
            from missions.platform.auv.glider import Glider
            class Pair(Fleet):
                platforms = [Topside, Glider]
                overrides = {"platform.glider.subsystem.sim.component.health.interval": 5}
            """})
    assert resolve(registry, "trial").to_dict()["platform"]["glider"]["subsystem"]["sim"]["component"]["health"]["interval"] == 5
    assert "sim" not in resolve(registry, "trial", mode="run").to_dict()["platform"]["glider"]["subsystem"]


def replay_glider(components: str = "[]", replay_components: str = "[]") -> dict:
    """The glider with Interprocess opted into replay, Logging not, and `components` and
    `replay_components` added."""
    return {**by_mode_glider(components),
            "core/missions/component/interprocess/interprocess.py": """
                class Interprocess(Component):
                    in_replay = True
                    params = {"socket": "gobyd", "moos": {"enabled": False, "port": 9000}}
                    plugs = ["gobyd.pb.cfg.j2"]
                """,
            "extra/missions/platform/auv/glider/glider_replay.py": f"""
                from missions.platform.auv.glider import Glider
                from missions.component.acomms.udp import Udp
                from missions.component.health import Health
                @variant("replay")
                class GliderReplay(Glider):
                    replay_components = {replay_components}
                """}


def glider_components(mission):
    return [c.name for c in mission.platform("glider").resolved_subsystems[0].components]


def test_replay_runs_only_components_that_opt_in(tree):
    m = resolve(tree(replay_glider("[by_mode(sim=Udp, run=Modem)]")), "trial", mode="replay")
    assert m.environment is None
    assert glider_components(m) == ["interprocess"]


def test_replay_runs_what_a_platform_or_by_mode_lists_for_it(tree):
    registry = tree(replay_glider("[by_mode(sim=Udp, replay=Modem)]", "[Health]"))
    assert glider_components(resolve(registry, "trial", "replay", mode="replay")) == [
        "interprocess", "acomms", "health"]
    assert glider_components(resolve(registry, "trial", "replay", mode="sim")) == [
        "interprocess", "logging", "health", "sim_only_thing", "acomms"]


def test_replay_skips_settings_for_components_it_leaves_out(tree):
    """The fleet sets the glider's logging level, and node.yml or --set may name a component of
    another mode; in replay Logging is absent, so neither is an error."""
    registry = tree(replay_glider())
    m = resolve(registry, "trial", mode="replay",
                node={"platform.glider.subsystem.main.component.logging.level": "TRACE"})
    assert glider_components(m) == ["interprocess"]
    with pytest.raises(MissionError, match="has no such parameter"):
        resolve(registry, "trial", mode="replay",
                node={"platform.glider.subsystem.main.component.typo.level": "TRACE"})


def test_replay_subsystem(tree):
    registry = tree({**replay_glider(), "extra/missions/platform/auv/glider/glider_player.py": """
        from missions.platform.auv.glider import Glider
        from missions.component.interprocess import Interprocess
        @variant("player")
        class GliderPlayer(Glider):
            subsystems = Glider.subsystems + [Subsystem("player", [Interprocess], mode="replay")]
        """})
    subsystems = lambda mode: [s.name for s in resolve(registry, "trial", "player", mode=mode)
                               .platform("glider").resolved_subsystems]
    assert subsystems("replay") == ["main", "player"]
    assert subsystems("sim") == subsystems("run") == ["main"]


def rerun_glider() -> dict:
    """The replay glider with a sim-only tracker that can run again on a recording."""
    return {**replay_glider("[GliderTracker]"), "extra/missions/component/glider_tracker/glider_tracker.py": """
        class GliderTracker(Component):
            sim_only = True
            replay_outputs = ["fixes"]
        """, "extra/missions/platform/auv/glider/glider.py": """
            from missions.platform.auv import Auv
            from missions.component.acomms.udp import Udp
            from missions.component.health import Health
            from missions.component.sim_only_thing import SimOnlyThing
            from missions.component.glider_tracker import GliderTracker
            class Glider(Auv):
                params = {"max_depth": 200, "speed": 0.3}
                components = Auv.components + [Health, SimOnlyThing, GliderTracker]
            """}


def test_rerun_keeps_the_named_components_in_replay(tree):
    registry = tree(rerun_glider())
    assert glider_components(resolve(registry, "trial", mode="replay")) == ["interprocess"]
    for name in ("tracker", "glider_tracker"):
        m = resolve(registry, "trial", mode="replay", rerun=[name])
        assert glider_components(m) == ["interprocess", "glider_tracker"]
        assert m.platform("glider").resolved_subsystems[0].components[1].mode == "replay"


def test_rerun_only_what_can_run_on_a_recording(tree):
    registry = tree(rerun_glider())
    with pytest.raises(MissionError, match="sim_only_thing .SimOnlyThing. cannot run on a recording"):
        resolve(registry, "trial", mode="replay", rerun=["sim_only_thing"])
    with pytest.raises(MissionError, match="--rerun nothing: no component of cruise trial"):
        resolve(registry, "trial", mode="replay", rerun=["tracker", "nothing"])
    with pytest.raises(MissionError, match="only a replay"):
        resolve(registry, "trial", rerun=["tracker"])
