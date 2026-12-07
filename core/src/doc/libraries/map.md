---
title: map
toolbox: core
kind: library
source: core/src/lib/map/
---

# map

*This section written by Claude*

`lamss_core_map` (`lamss/core/map/`, namespace `lamss::core::map`) turns the MOOS variables LAMSS
draws with into what goby_liaison's map reads. The [gateway plugin](moos_gateway_plugin.md) uses it
live, and `liblamss_core_log_convert.so` uses it to convert recorded alogs for replay, so a replayed
map is drawn by the same code as a live one, with or without a MOOSDB.

| Header | From | To |
|---|---|---|
| `node_report.h` | `NODE_REPORT` (`KEY=value,…`) | `lamss.core.LegacyNodeReport`, and `goby.middleware.frontseat.protobuf.NodeStatus` when `LAT` and `LON` are finite |
| `feature.h` | `OLD_VIEW_POINT`, `OLD_VIEW_POLYGON`, `OLD_VIEW_SEGLIST`, `VIEW_CIRCLE`, `MAP_FEATURE` | `goby.middleware.protobuf.map.Feature` |

`feature.h` is built only against a Goby with `goby/middleware/protobuf/map.pb.h`; the library then
defines `LAMSS_HAS_GOBY_MAP` for its users. The drawing rules (layers, expiry, ids) are on the
gateway plugin's page.

## Log converters

*This section written by Claude*

`core/src/lib/log_convert/map_converters.cpp` registers these with `lamss_log_convert`. Each takes a
MOOS entry and returns what the live gateway publishes for it, timed as the entry:

| Converter | MOOS variable | Output |
|---|---|---|
| `node_report_to_node_status` | `NODE_REPORT` | `LegacyNodeReport` on `lamss::moos::NODE_REPORT`, and `NodeStatus` on `goby::middleware::frontseat::node_status` |
| `old_view_point_to_feature` | `OLD_VIEW_POINT` | `Feature` on `goby::middleware::map::feature` |
| `old_view_polygon_to_feature` | `OLD_VIEW_POLYGON` | the same |
| `old_view_seglist_to_feature` | `OLD_VIEW_SEGLIST` | the same |
| `view_circle_to_feature` | `VIEW_CIRCLE` | the same |

A value that cannot be drawn gives no output, as the gateway publishes nothing for it. The rule
argument `layer` moves active features to another layer of the map.

In the `2019-2020-hybrid` rules (`core/src/lib/log_convert/rules/`) these variables come from each
node's alog and are not carried to a MOOSDB, so they are published once. The topside `.goby`'s
`lamss::moos::NODE_REPORT` holds the same reports as its alog and is dropped. The topside alog's
`VIEW_CIRCLE` and `OLD_VIEW_POLYGON` posted by the 2020 gateway are dropped too: they are its copies
of the tracker's `lamss::moos::view_geometry`, which the `.goby` keeps and the replay's gateway
draws. A MOOS entry's group is the client that posted it, which is how those rules tell them apart.

Tests: `lamss_core_map_feature` (the string conversions) and `lamss_core_log_convert_map_converters`
(each converter by name, on values from the ICEX 2020 alogs).
