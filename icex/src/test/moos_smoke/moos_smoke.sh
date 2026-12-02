#!/bin/bash
# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Starts uSimICEXMotion against a private MOOSDB, with the ICEX20 camp at the datum it used on
# 2020-03-10 and two buoys (one on the camp's floe, one drifting on its own), and checks that the
# camp and both buoys report. Paths come from the environment (see CMakeLists.txt).

set -euo pipefail

work=$(mktemp -d "${TMPDIR:-/tmp}/lamss_icex_moos_smoke.XXXXXX")
pids=()
cleanup() {
    for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
    wait 2>/dev/null || true
    if [ "${failed:-1}" -eq 1 ]; then
        for log in "$work"/*.log; do
            echo "==== $(basename "$log")"
            tail -n 40 "$log"
        done
    fi
    rm -rf "$work"
}
trap cleanup EXIT

# below Linux's ephemeral range (32768+), where a lingering client connection can hold a port
db_port=$((20005 + ($$ % 1200) * 10))

cat >"$work/smoke.moos" <<MOOS
ServerHost = localhost
ServerPort = $db_port
Community  = icex_smoke
LatOrigin  = 71.17911
LongOrigin = -142.40474

ProcessConfig = uSimICEXMotion
{
  camp_name: "sea_dragon"
  camp_drift_speed: 0.02
  camp_drift_heading: 176
  camp_rotation_ang_vel: 0.001
  beacon { depth: 30 dx: 1400 dy: -370 motion { type: BUOY_COUPLED_TO_CAMP } }
  beacon { depth: 90 dx: 470 dy: 1560 motion { type: BUOY_SEPARATE_FLOW drift_speed: 0.05 drift_heading: 90 } }
}
MOOS

(cd "$work" && exec "$LAMSS_MOOSDB" "$work/smoke.moos" >"$work/MOOSDB.log" 2>&1) &
pids+=($!)
sleep 1
(cd "$work" && exec "$LAMSS_USIMICEXMOTION" "$work/smoke.moos" >"$work/uSimICEXMotion.log" 2>&1) &
pids+=($!)

# the camp's node report comes every 10 s
"$LAMSS_MOOS_PROBE" "$db_port" 30 '?NODE_REPORT~NAME=sea_dragon' '?NODE_REPORT_HYDROPHONE_1~NAME=h1' \
    '?NODE_REPORT_HYDROPHONE_2~NAME=h2'
failed=0
