#!/bin/bash
# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Usage: gateway.sh [?VAR[~substring]]...
#
# Runs MOOSDB, gobyd and the installed lamss_goby_moos_gateway with a toolbox's plugin in
# LAMSS_GATEWAY_PLUGINS, then `goby test run` on GATEWAY_TEST, whose fixtures post the MOOS inputs.
# The arguments are what must reach MOOS meanwhile, checked by moos_probe. Paths come from the
# environment (see CMakeLists.txt).

set -euo pipefail

work=$(mktemp -d "${TMPDIR:-/tmp}/lamss_gateway_plugin.XXXXXX")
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
db_port=$((20007 + ($$ % 1200) * 10))
platform="lamss_gateway_plugin_$$"
interprocess="platform: \"$platform\" socket_name: \"$work/gobyd.manager\""

start() {
    local name=$1
    shift
    (cd "$work" && exec "$@" >"$work/$name.log" 2>&1) &
    pids+=($!)
}

printf 'ServerHost = localhost\nServerPort = %s\nCommunity  = gateway\n' "$db_port" >"$work/db.moos"
start MOOSDB "$LAMSS_MOOSDB" "$work/db.moos" --moos_port="$db_port"
start gobyd "$LAMSS_GOBYD" --interprocess "$interprocess"
cat >"$work/gateway.pb.cfg" <<CFG
interprocess { $interprocess }
moos { server: "localhost" port: $db_port }
[lamss.core.goby_gateway_config] { }
CFG
start goby_moos_gateway "$LAMSS_GOBY_MOOS_GATEWAY" "$work/gateway.pb.cfg"

if [ $# -gt 0 ]; then
    "$LAMSS_MOOS_PROBE" "$db_port" 40 "$@" >"$work/moos_expect.log" 2>&1 &
    probe_pid=$!
fi

libs=()
IFS=: read -ra load <<<"$LAMSS_TEST_LIBRARIES"
for lib in "${load[@]}"; do libs+=(-l "$lib"); done
"$LAMSS_GOBY" test run "$GATEWAY_TEST" "${libs[@]}" --log_dir "$work/goby_test" \
    -D PLATFORM="$platform" -D SOCKET_NAME="$work/gobyd.manager" \
    -D MOOS_PROBE="$LAMSS_MOOS_PROBE" -D MOOS_PORT="$db_port"
if [ -n "${probe_pid:-}" ]; then
    wait "$probe_pid"
fi
failed=0
