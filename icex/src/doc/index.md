# icex

*This section written by Claude*

The `icex` toolbox simulates the ICEX20 ice camp (Beaufort Sea, March 2020): a vehicle under drifting ice, tracked from four ice buoys and a hydrohole, with the tracker's position corrections sent back to the vehicle's HydroMAN navigation over acomms. It requires `core`, `autonomy`, `virtual_ocean`, `sonar`, `mit` and `hydroman`. Because `hydroman` builds HydroMAN from a private repository, CI builds `icex` in a job of its own, `build-icex`, which reads HydroMAN with a deploy key.

The toolbox is being ported in steps; this page lists what is here so far.

## Building

```sh
lamss toolbox activate icex
lamss build
```

It needs netsim (`libnetsim-dev`), and read access to HydroMAN; see the `hydroman` toolbox's page.

## Missions

*This section written by Claude*

[`icex20`](missions/icex20.md) simulates the ICEX20 tracking range: the camp, its four buoys, the hydrohole on a 25 kHz network of its own, and Macrura under the ice, which the camp can move to its 25 kHz modem.

| Component | Runs |
|---|---|
| `icex_tracker` | `lamss_icex_tracker`, with a UDP driver to netsim_udp per buoy and the hydrohole (to the netsim_udp of its `acomms.network` entry's `netsim_network`, if it has one) |
| `icex_optimizer` | `lamss_icex_optimizer` for one `vehicle` |
| `icex_sim` | `uSimICEXMotion` and an iNetSimManager per modem |
| `icex_nav` | [`pICEXNav`](apps/pICEXNav.md) on the vehicle: camp following (the camp's position and drift, which pLamssMissionManager's `follow_reference` follows), and with `hydroman` the fixes and drift for HydroMAN; with `transmit_swap`, the 10/25 kHz modem swap |
| `acomms` (`tracker`) | pAcommsHandler, through the tracker |
| `tracking_result` (acomms message) | `TrackingResult`, posted as `ICEX20_TRACKING_VEHICLE_POS_IN` on the vehicle |
| `vehicle_transmit_selection` (acomms message) | `VehicleTransmitSelection` from the topside (`ICEX_VEHICLE_TRANSMIT_SELECTION_OUT` or Liaison's Commander), posted as `ICEX_VEHICLE_TRANSMIT_SELECTION_IN` on the vehicle |

## Contents

| | |
|---|---|
| [`lamss_icex_tracker`](apps/lamss_icex_tracker.md) | Topside tracking range: relays acomms through the buoy modems, times the vehicle's transmissions, trilaterates it and sends `TrackingResult` |
| [`lamss_icex_optimizer`](apps/lamss_icex_optimizer.md) | Chooses the transmit buoy and the receive layer from the virtual ocean's predicted performance |
| `lamss_icex_trilateration` | The tracker's least-squares fix, its error and the 95 % error ellipse |
| [`pICEXNav`](apps/pICEXNav.md) | The vehicle's side: the camp's position for following it, and the tracking range's fixes and the camp's drift into HydroMAN 3 |
| [`uSimICEXMotion`](apps/uSimICEXMotion.md) | Simulated ice camp and buoys: drifts and rotates the camp, moves the buoys with it or on their own floes, and publishes their node reports |
| `liblamss_icex_moos_gateway_plugin` | Gateway plugin: hydrophone receive depths (`ICEX_HYDROPHONE_RX_DEPTH_H<n>`) from transmit changes, and pAcommsHandler's configuration, queue and modem traffic for the Liaison ICEX tab. A platform loads it with its interprocess component's `gateway_plugins` |
| [`liblamss_icex_liaison`](libraries/liaison.md) | goby_liaison's ICEXAcomms tab: pAcommsHandler's messages, queues, MAC cycle and driver, and the tracker's modems and selection. Built when the `gui` toolbox is active; Sea Dragon's viewer loads it |
| [`liblamss_icex_log_convert`](libraries/log_convert.md) | `lamss_log_convert` plugin and `2019-2020-hybrid` rules: the 2020 topside `.goby` logs to today's types and groups, for replay |
| `lamss.icex` protos | `TrackingResult` (the tracker's correction to the vehicle, DCCL ID 5128), `VehicleTransmitSelection` (5134), the transmit and receive selection messages, and `ICEXOptimizerData` |
| `lamss/icex/groups.h` | Goby groups for the tracker's modem traffic, the transmit selection and the Liaison ICEX tab |

`TrackingResult` must fit the 64-byte Micro-Modem frame the ICEX20 acomms cycle used; `lamss_icex_protobuf_dccl` checks its largest encoding.
