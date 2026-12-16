#!/bin/bash
set -euo pipefail
fail() { echo "ModArena configuration error: $*" >&2; exit 64; }
mode=${MODE:-DM}
map=${ARENA:-PumpHouse}
profile=${PROFILE:-Foundry}
slots=${SLOTS:-2}
goal=${GOAL:-0}
clock=${TIME_LIMIT:-600}
switches=${SWITCHES:-0}
case $mode in DM|TDM|CTF|INSTAGIB|FREEZE|INSTAFREEZE) ;; *) fail "unsupported MODE";; esac
case $map in
    PumpHouse|Foundry|Spillway) ;;
    Cableworks|Sunlock) [[ $mode == CTF ]] || fail "fortresses require CTF" ;;
    *) fail "unsupported ARENA" ;;
esac
[[ $profile == Foundry || $profile == Orbit ]] || fail "unsupported PROFILE"
[[ $slots =~ ^([2-9]|1[0-6])$ ]] || fail "SLOTS must be 2..16"
[[ $goal =~ ^([0-9]|[12][0-9]|30)$ ]] || fail "GOAL must be 0..30"
[[ $clock =~ ^(0|[1-9][0-9]{0,4})$ ]] && ((clock<=86400)) || fail "TIME_LIMIT must be 0..86400"
[[ $switches =~ ^([0-9]|1[0-5])$ ]] || fail "SWITCHES must be 0..15"
args=(-server -port=7777 -nullrhi -unattended -nosound -nop4 -NoSteam -stdout -FullStdOutLogOutput -ArenaStats "-ArenaMaxPlayers=$slots")
url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$map?Mode=$mode?Profile=$profile?Switches=$switches?Target=$goal?TimeLimit=$clock"
case ${SCENARIO:-Game} in
    Game) url+="?Front=Room"; args+=(-HumansOnly) ;;
    RoundProof) args+=(-NetProof -DmProof) ;;
    Reconnect) args+=(-NetProof -SessionStress) ;;
    *) fail "unsupported SCENARIO" ;;
esac
# When paired with the matching installed 5.9 build, use its network changelist.
if [[ -n ${NETWORK_VERSION:-} ]]; then
    [[ $NETWORK_VERSION =~ ^[1-9][0-9]{0,9}$ ]] || fail "invalid NETWORK_VERSION"
    args+=("-networkversionoverride=$NETWORK_VERSION")
fi
if [[ ${1:-} == --check ]]; then printf '%s\n' "$url" "${args[@]}"; exit; fi
exec ./ModArena/Binaries/Linux/ModArenaServer ModArena "$url" "${args[@]}"
