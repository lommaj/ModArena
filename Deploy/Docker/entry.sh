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
game=ArenaMode
case $mode in
    SALTRUN)
        game=SaltRunMode
        map=${ARENA:-Saltworks}
        [[ $map == Saltworks ]] || fail "SALTRUN requires Saltworks"
        case "$goal" in
            0|2) goal=2 ;;
            3) [[ ${MODARENA_SERIES:-} == overtime-v1 ]] || fail "this image does not support overtime" ;;
            *) fail "SALTRUN needs a win target of two or three" ;;
        esac
        clock=0 ;;
    RELAY)
        game=RelayMode
        mode=CTF
        map=${ARENA:-Sunlock}
        [[ $map == Sunlock || $map == Cableworks ]] || fail "RELAY requires a fortress" ;;
    CIRCUIT)
        [[ ${MODARENA_CONVERSIONS:-} == SALTRUN,RELAY,SURGE,CIRCUIT ]] || fail "this image does not support CIRCUIT"
        [[ $profile == Foundry ]] || fail "CIRCUIT requires the Foundry profile"
        [[ $map == PumpHouse || $map == Foundry || $map == Spillway ]] || fail "unsupported CIRCUIT arena"
        game=CircuitMode
        mode=DM ;;
    SURGE)
        game=SurgeMode
        mode=DM
        map=${ARENA:-Conduit}
        profile=${PROFILE:-Surge}
        [[ $map == Conduit && $profile == Surge ]] || fail "SURGE requires Conduit and the Surge profile" ;;
    DM|TDM|CTF|INSTAGIB|FREEZE|INSTAFREEZE)
        case $map in
            PumpHouse|Foundry|Spillway) ;;
            Cableworks|Sunlock) [[ $mode == CTF ]] || fail "fortresses require CTF" ;;
            *) fail "unsupported ARENA" ;;
        esac ;;
    *) fail "unsupported MODE" ;;
esac
[[ $game == SurgeMode || $profile == Foundry || $profile == Orbit ]] || fail "unsupported PROFILE"
if [[ -v COMMUNITY_ID || -v HOST_RECEIPT || -v COMMUNITY_ART || -v COMMUNITY_RESOURCES || -v COMMUNITY_INTERVALS ]]; then
    [[ ${MODARENA_COMMUNITY:-} == receipts-v1 ]] || fail "image does not support community hosting"
    [[ $game == ArenaMode && $profile == Foundry && ${SCENARIO:-Game} == Game &&
       ( $mode == DM || $mode == TDM || $mode == CTF ) ]] || fail "unsupported community playlist"
    [[ ${COMMUNITY_ID:-} =~ ^[a-zA-Z0-9_-]{1,40}$ ]] || fail "invalid community ID"
    case ${COMMUNITY_ID^^} in
        COMMUNITY_*|CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9]|FOUNDRY|ORBIT|SURGE|SALTRUN) fail "reserved community ID" ;;
    esac
    [[ ${HOST_RECEIPT:-} =~ ^[0-9a-f]{64}(,[0-9a-f]{64}){0,3}$ ]] || fail "invalid community receipts"
    if [[ -v COMMUNITY_ART ]]; then
        [[ $COMMUNITY_ART == glyphs-v1 && ${MODARENA_ART:-} == glyphs-v1 ]] || fail "unsupported community artwork"
    fi
    if [[ -v COMMUNITY_RESOURCES ]]; then
        [[ $COMMUNITY_RESOURCES == charges-v1 && ${MODARENA_RESOURCES:-} == charges-v1 &&
           ${COMMUNITY_ART:-} == glyphs-v1 ]] || fail "unsupported community resources"
    fi
    if [[ -v COMMUNITY_INTERVALS ]]; then
        [[ $COMMUNITY_INTERVALS == intervals-v1 && ${MODARENA_INTERVALS:-} == intervals-v1 &&
           ${COMMUNITY_RESOURCES:-} == charges-v1 ]] || fail "unsupported community action timing"
    fi
    profile="Community_$COMMUNITY_ID"
fi
[[ $game == ArenaMode || ${SCENARIO:-Game} == Game ]] || fail "conversion requires a playable room"
[[ $slots =~ ^([2-9]|1[0-6])$ ]] || fail "SLOTS must be 2..16"
[[ $goal =~ ^([0-9]|[12][0-9]|30)$ ]] || fail "GOAL must be 0..30"
[[ $clock =~ ^(0|[1-9][0-9]{0,4})$ ]] && ((clock<=86400)) || fail "TIME_LIMIT must be 0..86400"
if [[ $mode == FREEZE || $mode == INSTAFREEZE ]]; then
    if ((goal < 3)); then goal=3; fi
    clock=0
fi
[[ $switches =~ ^([0-9]|1[0-5])$ ]] || fail "SWITCHES must be 0..15"
if [[ $game == SurgeMode ]]; then switches=$((switches | 2)); fi
args=(-server -port=7777 -nullrhi -unattended -nosound -nop4 -NoSteam -stdout -FullStdOutLogOutput -ArenaStats "-ArenaMaxPlayers=$slots")
if [[ -v HOST_RECEIPT ]]; then args+=("-ArenaHostReceipt=$HOST_RECEIPT"); fi
url="/Engine/Maps/Entry?game=/Script/ModArena.$game?Arena=$map?Mode=$mode?Profile=$profile?Switches=$switches?Target=$goal?TimeLimit=$clock"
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
