#!/bin/bash
# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Runs a MOOSDB with the autonomy MOOS apps and checks that each connects and does its job.
# Tool and target paths come from the environment (see CMakeLists.txt). The MOOSDB gets this
# run's own port, so parallel runs and other MOOS communities on the machine are left alone.

set -euo pipefail

work=$(mktemp -d "${TMPDIR:-/tmp}/lamss_autonomy_moos_smoke.XXXXXX")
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

db_port=$((24000 + ($$ % 4000)))
backseat_port=$((db_port + 4000))

start() {
    local name=$1
    shift
    (cd "$work" && exec "$@" >"$work/$name.log" 2>&1) &
    pids+=($!)
}

step() { printf '\n== %s\n' "$1"; }

probe() { "$LAMSS_MOOS_PROBE" "$db_port" 15 "$@"; }

nmea_checksum() {
    local body=$1 sum=0 i c
    for ((i = 0; i < ${#body}; i++)); do
        printf -v c '%d' "'${body:i:1}"
        sum=$((sum ^ c))
    done
    printf '%02x' "$sum"
}

# Prints the first sentence from the backseat connection (fd 3) whose body (between $ and *)
# matches the glob $1, after checking its checksum.
expect_nmea() {
    local line body end=$((SECONDS + 15))
    while [ "$SECONDS" -lt "$end" ] && IFS= read -r -t 5 line <&3; do
        line=${line%$'\r'}
        body=${line#\$}
        body=${body%\**}
        # shellcheck disable=SC2254 # $1 is a glob
        case $body in
            $1)
                if [ "${line##*\*}" != "$(nmea_checksum "$body")" ]; then
                    echo "bad checksum: $line" >&2
                    return 1
                fi
                echo "$line"
                return 0
                ;;
        esac
    done
    echo "never received $1" >&2
    return 1
}

write_moos() {
    local name=$1 body=$2
    cat >"$work/$name.moos" <<EOM
ServerHost = localhost
ServerPort = $db_port
Community  = smoke
LatOrigin  = 42.358
LongOrigin = -71.087

$body
EOM
}

write_moos db ""
start MOOSDB "$LAMSS_MOOSDB" "$work/db.moos" --moos_port="$db_port"

write_moos pLamssMissionManager 'ProcessConfig = pLamssMissionManager
{
  common { app_tick: 4 comm_tick: 10 log: false }
  topside_name: "topside"
  initial_deploy {
    Deploy_Mode: DEPLOY_MODE_LOITER
    Deploy_X: 0
    Deploy_Y: 0
    Deploy_Speed: 1.8
    Deploy_Upper_Depth: 15
  }
}'
start pLamssMissionManager "$LAMSS_PLAMSSMISSIONMANAGER" "$work/pLamssMissionManager.moos"

write_moos pTetraHoming 'ProcessConfig = pTetraHoming
{
  AppTick = 4
  CommsTick = 4
  RETURN_UPDATE_VAR = HOMING_CONFIG
  ABORT_UPDATE_VAR = ABORT_HEADING
}'
start pTetraHoming "$LAMSS_PTETRAHOMING" "$work/pTetraHoming.moos" --alias=pTetraHoming

write_moos pGateway 'ProcessConfig = pGateway
{
  AppTick = 4
  CommsTick = 4
  deploy_latitude = 42.36
  deploy_longitude = -71.08
  deploy_depth = 10
}'
start pGateway "$LAMSS_PGATEWAY" "$work/pGateway.moos"

write_moos uMVS_Bluefin 'ProcessConfig = uMVS_Bluefin
{
  AppTick = 10
  CommsTick = 10
  ADD_AUV = pose=[4x1]{0,0,-1,90},name=smoke,InputPrefix=,OutputPrefix=FRONTSEAT_
  TideHeight = 0
  InstantLogAcoustics = false
}'
start uMVS_Bluefin "$LAMSS_UMVS_BLUEFIN" "$work/uMVS_Bluefin.moos"

write_moos iBackSeatServer "ProcessConfig = iBackSeatServer
{
  AppTick = 4
  CommsTick = 4
  BackSeatPort = $backseat_port
  dvl_ice_track = 0
  ice_thickness = 0
  ice_roughness_mean = 0
  ice_roughness_stdev = 0
  simulate_dvl_range = 0
}"
start iBackSeatServer "$LAMSS_IBACKSEATSERVER" "$work/iBackSeatServer.moos"

write_moos pFrontSeatData 'ProcessConfig = pFrontSeatData
{
  common { app_tick: 4 comm_tick: 10 log: false }
}'
start pFrontSeatData "$LAMSS_PFRONTSEATDATA" "$work/pFrontSeatData.moos"

write_moos pControlEngine_Vlamss 'ProcessConfig = pControlEngine_Vlamss
{
  AppTick = 4
  CommsTick = 4
  ADD_VEHICLE_PITCH_LIMIT: mode_id=1, value=20
  ADD_DEPTH_P_GAIN: mode_id=1, value=30
  ADD_DEPTH_MAX_INTEGRAL: mode_id=1, value=3
  ADD_PITCH_P_GAIN: mode_id=1, value=0.5
  ADD_PITCH_MAX_INTEGRAL: mode_id=1, value=5
  ADD_ROLL_MAX_INTEGRAL: mode_id=1, value=5
  ADD_HEADING_MAX_INTEGRAL: mode_id=1, value=100
  ADD_SPEED_MAX_INTEGRAL: mode_id=1, value=50
}'
start pControlEngine_Vlamss "$LAMSS_PCONTROLENGINE_VLAMSS" "$work/pControlEngine_Vlamss.moos" \
    --alias=pControlEngine_Vlamss

write_moos pActuatorMap_HybridUUV 'ProcessConfig = pActuatorMap_HybridUUV
{
  AppTick = 4
  CommsTick = 4
  glide_mode_trim_tank_arrangement = fwd_aft
  glide_mode_trim_tank_type = variable_weight
  main_ballast_tank_type = variable_buoyancy
}'
start pActuatorMap_HybridUUV "$LAMSS_PACTUATORMAP_HYBRIDUUV" "$work/pActuatorMap_HybridUUV.moos" \
    --alias=pActuatorMap_HybridUUV

# a different output prefix, so that its vehicle and uMVS_Bluefin's do not share FRONTSEAT_*
write_moos uSimUnderseaVehicle_Vlamss 'ProcessConfig = uSimUnderseaVehicle_Vlamss
{
  AppTick = 4
  CommsTick = 4
  is_cray = false
  log_path = .
  log_name__time_sufix = false
  umvs_bluefin_legacy_output_prefix = HYBRID_
  HULLFORM_PROFILE: mass=8.65, buoyancy_kg=8.65, xg=0.046, xb=0.046, zb=-0.01, ixx=0.017, iyy=0.402, izz=0.402, length=0.912, diameter=0.124, cd=1.1, cd_res=0.008, cd_axial=0.02, profile = 0.456:0.0| 0.253:0.062| -0.253:0.062| -0.456:0.0
  ADD_ACTUATOR: name=prop, index=21, type=fixed_thruster, Xprop=3.9763
  ADD_ACTUATOR: name=rudder_top, index=22, type=control_surface, orientation=0, xg=-0.42, xb=-0.42, zg=-0.0285, zb=-0.0285, surface_area=0.000977, surface_ar=3, surface_deltae=0.9
  ADD_ACTUATOR: name=rudder_btm, index=23, type=control_surface, orientation=0, xg=-0.42, xb=-0.42, zg=0.0285, zb=0.0285, surface_area=0.000977, surface_ar=3, surface_deltae=0.9
  ADD_ACTUATOR: name=elevator_port, index=24, type=control_surface, orientation=90, xg=-0.42, xb=-0.42, yg=-0.0285, yb=-0.0285, surface_area=0.000977, surface_ar=3, surface_deltae=0.9
  ADD_ACTUATOR: name=elevator_stbd, index=25, type=control_surface, orientation=90, xg=-0.42, xb=-0.42, yg=0.0285, yb=0.0285, surface_area=0.000977, surface_ar=3, surface_deltae=0.9
  ADD_ACTUATOR: name=fwd_trim_tank, index=28, type=buoyancy_engine, xg=0.4, xb=0.4, mass=1, buoyancy_kg=1
  ADD_ACTUATOR: name=aft_trim_tank, index=29, type=buoyancy_engine, xg=-0.4, xb=-0.4, mass=1, buoyancy_kg=1
}'
start uSimUnderseaVehicle_Vlamss "$LAMSS_USIMUNDERSEAVEHICLE_VLAMSS" \
    "$work/uSimUnderseaVehicle_Vlamss.moos" --alias=uSimUnderseaVehicle_Vlamss

write_moos iLamssFrontSeat 'ProcessConfig = iLamssFrontSeat
{
  common { app_tick: 4 comm_tick: 10 log: false }
}'
start iLamssFrontSeat "$LAMSS_ILAMSSFRONTSEAT" "$work/iLamssFrontSeat.moos"

failed=1

step "Every app connects"
probe '?DB_CLIENTS~pLamssMissionManager' '?DB_CLIENTS~pTetraHoming' '?DB_CLIENTS~pGateway' \
    '?DB_CLIENTS~uMVS_Bluefin' '?DB_CLIENTS~iBackSeatServer' '?DB_CLIENTS~pFrontSeatData' \
    '?DB_CLIENTS~pControlEngine_Vlamss' '?DB_CLIENTS~pActuatorMap_HybridUUV' \
    '?DB_CLIENTS~uSimUnderseaVehicle_Vlamss' '?DB_CLIENTS~iLamssFrontSeat'

step "pLamssMissionManager: LAMSS_DEPLOY for this vehicle starts DEPLOY"
probe '?MISSION_STATE~ALLSTOP' '?HOMING_X'
probe 'VEHICLE_ID#=2' '?VEHICLE_ID'
probe 'LAMSS_DEPLOY_IN=@PB[lamss.autonomy.LAMSS_DEPLOY] _rcv_id: 2 _src_id: 1 Deploy_Mode: DEPLOY_MODE_LOITER Deploy_X: 100 Deploy_Y: 100 Deploy_Speed: 1.8 Deploy_Upper_Depth: 15' \
    '?MISSION_STATE~DEPLOY'

step "pTetraHoming: without a beacon fix, home on the mission manager's beacon estimate"
probe 'BEACON_UPDATE=beacon_x=30,beacon_y=40' DEPLOY_MISSION=RETURN \
    '?HOMING_STATION~point=30,40' '?HOMING_CONFIG~center_assign = 30,40' '?HOMING_LOCK~FALSE'

step "pGateway: fixed ship node report"
probe '?NODE_REPORT_NMEA_SHIP~TYPE=ship' '?NAV_DEPTH'

step "uMVS_Bluefin: vehicle state under thrust"
probe 'DESIRED_THRUST#=50' '?FRONTSEAT_DEPTH' '?FRONTSEAT_SPEED'

step "iBackSeatServer: Huxley NMEA to a TCP client, BPRMB to DESIRED_*"
exec 3<>"/dev/tcp/127.0.0.1/$backseat_port"
expect_nmea 'BFMSC,*,Running'
nvg=$(expect_nmea 'BFNVG,*')
echo "$nvg"
IFS=, read -r -a f <<<"$nvg"
# the origin, 42.358 N 71.087 W, as ddmm.mmmm and dddmm.mmmm, and a depth
[[ ${f[2]} == 4221.* && ${f[3]} == N && ${f[4]} == 07105.* && ${f[5]} == W && -n ${f[8]} ]] ||
    { echo "unexpected BFNVG fields" >&2; exit 1; }
expect_nmea 'BFNVR,*'
probe '?DESIRED_HEADING~123' '?DESIRED_DEPTH~45' '?DESIRED_SPEED~1.5' \
    '?RAW_MSG_FROM_BACKSEAT~BPRMB' &
probe_pid=$!
sleep 1
# as iFrontSeat_bluefin sends it: heading, depth, depth mode, speed, speed mode, heading mode
rmb="BPRMB,$(date -u +%H%M%S).00,123,45,0,1.5,1,0"
printf '$%s*%s\r\n' "$rmb" "$(nmea_checksum "$rmb")" >&3
wait "$probe_pid"
expect_nmea 'BFACK,*,RMB,*,1,2,0,general ack'
exec 3<&-

step "pFrontSeatData: uMVS_Bluefin's FRONTSEAT_* become NAV_*, TRUE_* and an altitude"
probe 'BATHY_Z#=-100' '?ACTUAL_ALTITUDE' '?TRUE_X' '?NAV_PITCH'

step "iLamssFrontSeat: FRONTSEAT_* to a NodeStatus named for the community, and Huxley NMEA"
probe '?IFS_NODE_STATUS~name: "smoke"' '?IFS_DATA_IN~node_status' '?IFS_RAW_IN~BFNVG'

step "pControlEngine_Vlamss: a depth error becomes a pitch demand, clipped to the mode's limit"
probe 'DESIRED_DEPTH#=200' '?PID_DESIRED_PITCH~20' '?CONTROL_COMMAND~corrective_pitch'

step "pActuatorMap_HybridUUV: CONTROL_COMMAND to actuators, GLIDER_MODE to VEHICLE_MODE"
probe '?ACTUATOR_DATA~prop'
probe GLIDER_MODE=active '?VEHICLE_MODE~gliding' '?ACTUATOR_DATA~fwd_trim_tank'

step "uSimUnderseaVehicle_Vlamss: ACTUATOR_DATA moves the vehicle"
probe '?HYBRID_DEPTH' '?HYBRID_LATITUDE' '?RAW_IMU_DATA~euler_angles' '?ACTUATOR_STATUS~actuator2'

failed=0
echo
echo "autonomy MOOS smoke test passed"
