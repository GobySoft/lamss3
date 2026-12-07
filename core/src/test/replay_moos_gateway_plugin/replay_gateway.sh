#!/bin/bash
# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Runs MOOSDB, gobyd and goby_moos_gateway with the lamss plugin and the replay plugin. `goby test
# run replay_gateway.yml` publishes lamss.core.MOOSVariable messages as a replay does; moos_probe
# checks that each reaches the MOOSDB under its own key, from the replay plugin's client, with the
# recorded source as its source aux, and that one published on another group does not.

set -euo pipefail

work=$(mktemp -d "${TMPDIR:-/tmp}/lamss_replay_gateway.XXXXXX")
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

base=$((21200 + ($$ % 1200) * 10))
db_port=$base
platform="lamss_replay_gateway_$$"
interprocess="platform: \"$platform\" socket_name: \"$work/gobyd.manager\""

start() {
    local name=$1
    shift
    (cd "$work" && exec "$@" >"$work/$name.log" 2>&1) &
    pids+=($!)
}

cat >"$work/db.moos" <<MOOS
ServerHost = localhost
ServerPort = $db_port
Community  = replay
MOOS
start MOOSDB "$LAMSS_MOOSDB" "$work/db.moos" --moos_port="$db_port"
start gobyd "$LAMSS_GOBYD" --interprocess "$interprocess"

cat >"$work/gateway.pb.cfg" <<CFG
interprocess { $interprocess }
moos { server: "localhost" port: $db_port }
[lamss.core.goby_gateway_config] { }
CFG
GOBY_MOOS_GATEWAY_PLUGINS="$LAMSS_GATEWAY_PLUGIN:$LAMSS_REPLAY_GATEWAY_PLUGIN" \
    start goby_moos_gateway "$LAMSS_GOBY_MOOS_GATEWAY" "$work/gateway.pb.cfg"

failed=1

"$LAMSS_MOOS_PROBE" "$db_port" 20 '?DB_CLIENTS~lamss::replay::moos' \
    '?REPLAY_STRING~line two' '?REPLAY_DOUBLE~3.25' '?REPLAY_SUBGROUP~subgroup' \
    '?NODE_REPORT~NAME=replayed' '?REPLAY_OTHER_GROUP' >"$work/probe.out" 2>&1 &
probe_pid=$!

"$LAMSS_GOBY" test run "$LAMSS_REPLAY_TEST" -l "$LAMSS_CORE_PROTOBUF" --log_dir "$work/goby_test" \
    -D PLATFORM="$platform" -D SOCKET_NAME="$work/gobyd.manager" \
    -D MOOS_PROBE="$LAMSS_MOOS_PROBE" -D MOOS_PORT="$db_port"

# REPLAY_OTHER_GROUP is never posted, so the probe times out; everything else must be in its output
wait "$probe_pid" || true
cat "$work/probe.out"
expect() {
    grep -qF -- "$1" "$work/probe.out" || { echo "MOOSDB never saw: $1"; exit 1; }
}
expect "REPLAY_STRING [lamss::replay::moos|pRecorded]: line one"
expect "REPLAY_DOUBLE [lamss::replay::moos|pRecorded]: 3.25"
expect "REPLAY_SUBGROUP [lamss::replay::moos]: subgroup"
expect "NODE_REPORT [lamss::replay::moos]: NAME=replayed"
if grep -q "^REPLAY_OTHER_GROUP " "$work/probe.out"; then
    echo "posted a MOOSVariable published outside lamss::replay::moos"
    exit 1
fi

failed=0
echo
echo "replay gateway plugin test passed"
