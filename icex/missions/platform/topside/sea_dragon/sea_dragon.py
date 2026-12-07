# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
"""Ice Camp Sea Dragon, the ICEX20 topside. In simulation it runs the whole tracking range: the
ice camp and its buoys (`icex_sim`), the buoys' modems through lamss_icex_tracker and the transmit
optimizer in main, and the acoustic network (`net_sim` with iBellhop) and uSimModemRange's group
velocities in a net_sim subsystem, as the MIT topside's netsim variant has it, so that netsim's
reports of each modem stay out of main. The hydrohole's modem is on a second, 25 kHz network with
Macrura's listen modem, and its ranges are kept: it hears Macrura only on that modem, when its range
alone still sends Macrura the camp's position, without a fix. pMOOSLink carries the group
velocities and the optimizer's performance requests between the two. Its pAcommsHandler reaches the
vehicles through the tracker. With the gui toolbox active its goby_liaison has the ICEX tab. In
replay it keeps its gateway plugins and adds the Display Center; nothing that transmits, tracks or
simulates runs, unless re-run (`--rerun`). A replay shifts the tracker's fix times with the rest, so a
re-run tracker's fixes and the recorded ones are of the same vehicle transmissions."""

from lamss.mission import Subsystem, optional, replace

from missions.component.acomms.tracker import TrackerAcomms
from missions.component.bellhop import Bellhop
from missions.component.health import Health
from missions.component.icex_optimizer import IcexOptimizer
from missions.component.icex_sim import IcexSim
from missions.component.icex_tracker import TRACKING_TIME_FIELDS, IcexTracker
from missions.component.interprocess import Interprocess
from missions.component.logging import Logging
from missions.component.modem_range import ModemRange
from missions.component.moos_link import MoosLink
from missions.component.net_sim import NetSim
from missions.component.replay import TIME_FIELDS, Replay
from missions.platform.topside import Topside

GATEWAY_PLUGINS = ["liblamss_virtual_ocean_moos_gateway_plugin.so", "liblamss_icex_moos_gateway_plugin.so"]
LIAISON_PLUGINS = ["liblamss_icex_liaison.so"]
NET_SIM_LINK = MoosLink(inputs=["PERFORMANCE_REQUEST"], outputs=["TRANSMISSION_GRP_VEL", "PERFORMANCE_RESPONSE"])
ICEX_TIME_FIELDS = TRACKING_TIME_FIELDS + [
    {"type": "netsim.protobuf.ObjFuncRequest", "field": "request_time", "udunits": "s"},
    {"type": "netsim.protobuf.ObjFuncResponse", "field": "request_time", "udunits": "s"},
    {"type": "lamss.virtual_ocean.TransmitGroupVelocity", "field": "timestamp", "udunits": "s"}]


class SeaDragon(Topside):
    params = {"modem_id": 1}
    components = replace(replace(Topside.components, Interprocess, Interprocess(gateway_plugins=GATEWAY_PLUGINS)),
                         optional("viewer"), optional("viewer", liaison_plugins=LIAISON_PLUGINS)) + [
        TrackerAcomms, IcexTracker(omit_hydrohole=False), IcexSim, IcexOptimizer(vehicle="macrura")]
    subsystems = Topside.subsystems + [Subsystem("net_sim", [
        Interprocess, Health, Logging, NetSim(networks=["25khz"]), Bellhop,
        ModemRange(mobile_nodes=["macrura"], modem_moorings=["h1", "h2", "h3", "h4"]), NET_SIM_LINK], mode="sim")]
    replay_components = replace(Topside.replay_components, Replay,
                                Replay(time_fields=TIME_FIELDS + ICEX_TIME_FIELDS)) + [optional("displays")]
