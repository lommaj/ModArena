#!/bin/bash
set -euo pipefail
fail() { echo "ModArena configuration error: $*" >&2; exit 64; }
mode=${MODE:-DM}
map=${ARENA:-PumpHouse}
profile=${PROFILE:-Foundry}
slots=${SLOTS:-8}
bot_slots=${BOT_SLOTS:-0}
goal=${GOAL:-0}
clock=${TIME_LIMIT:-600}
switches=${SWITCHES:-0}
port=${PORT:-7777}
enable_stats=${ENABLE_STATS:-1}
game=ArenaMode
# Sunlock and Cableworks are retired. An old setting that still names one runs 2Fort.
[[ $map != Sunlock && $map != Cableworks ]] || { map=2Fort; ARENA=2Fort; }
case $mode in
    SALTRUN)
        game=SaltRunMode
        map=${ARENA:-Saltworks}
        [[ $map == Saltworks || $map == DustII || $map == Inferno || $map == Nuke || $map == Office ]] || fail "SALTRUN requires a Modern Strike arena"
        case "$goal" in
            0|2) goal=2 ;;
            3) [[ ${MODARENA_SERIES:-} == overtime-v1 ]] || fail "this image does not support overtime" ;;
            7|13) ;;
            *) fail "SALTRUN needs a win target of 2, 3, 7, or 13" ;;
        esac
        clock=0 ;;
    RELAY|RELAY_AD)
        game=RelayMode
        if [[ $mode == RELAY_AD ]]; then
            mode=AD
            map=${ARENA:-Dustbowl}
            [[ $map == Dustbowl ]] || fail "RELAY_AD requires Dustbowl"
        else
            mode=CTF
            map=${ARENA:-2Fort}
            [[ $map == 2Fort || $map == Well || $map == Badlands || $map == Dustbowl ]] || fail "RELAY requires a fortress"
        fi ;;
    CIRCUIT|CIRCUIT_CTF|CIRCUIT_DOM)
        [[ ${MODARENA_CONVERSIONS:-} == SALTRUN,RELAY,SURGE,CIRCUIT ]] || fail "this image does not support CIRCUIT"
        [[ $profile == Foundry ]] || fail "CIRCUIT requires the Foundry profile"
        game=CircuitMode
        if [[ $mode == CIRCUIT_CTF ]]; then
            mode=CTF
            map=${ARENA:-FacingWorlds}
            [[ $map == 2Fort || $map == SpaceCTF || $map == FacingWorlds ]] || fail "unsupported CIRCUIT_CTF arena"
        elif [[ $mode == CIRCUIT_DOM ]]; then
            mode=DOM
            map=${ARENA:-Deck16}
            [[ $map == PumpHouse || $map == Foundry || $map == Spillway || $map == Orbital || $map == LongestYard || $map == CampingGrounds || $map == Deck16 || $map == Morpheus ]] || fail "unsupported CIRCUIT_DOM arena"
        else
            mode=DM
            [[ $map == PumpHouse || $map == Foundry || $map == Spillway || $map == Orbital || $map == LongestYard || $map == CampingGrounds || $map == Deck16 || $map == Morpheus ]] || fail "unsupported CIRCUIT arena"
        fi ;;
    SURGE)
        game=SurgeMode
        mode=DM
        map=${ARENA:-Conduit}
        profile=${PROFILE:-Surge}
        [[ $map == Conduit && $profile == Surge ]] || fail "SURGE requires Conduit and the Surge profile" ;;
    INSTAFREEZECTF)
        map=${ARENA:-2Fort}
        [[ $map == 2Fort || $map == SpaceCTF || $map == FacingWorlds ]] || fail "INSTAFREEZECTF requires a CTF arena" ;;
    DM|TDM|CTF|INSTAGIB|FREEZE|INSTAFREEZE|DUEL|CLANARENA|DOM)
        case $map in
            PumpHouse|Foundry|Spillway|Orbital|LongestYard|CampingGrounds|Deck16|Morpheus)
                [[ $mode != CTF ]] || fail "CTF requires 2Fort, SpaceCTF, or FacingWorlds" ;;
            SpaceCTF|FacingWorlds|2Fort|Well|Badlands)
                [[ $mode == CTF ]] || fail "fortresses require CTF" ;;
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
           $COMMUNITY_ART == glyphs-v1 ]] || fail "unsupported community resources"
    fi
    if [[ -v COMMUNITY_INTERVALS ]]; then
        [[ $COMMUNITY_INTERVALS == intervals-v1 && ${MODARENA_INTERVALS:-} == intervals-v1 &&
           $COMMUNITY_RESOURCES == charges-v1 ]] || fail "unsupported community action timing"
    fi
    profile="Community_$COMMUNITY_ID"
fi
[[ $game == ArenaMode || ${SCENARIO:-Game} == Game ]] || fail "conversion requires a playable room"
[[ $slots =~ ^([2-9]|1[0-6])$ ]] || fail "SLOTS must be 2..16"
[[ $bot_slots =~ ^[0-4]$ ]] || fail "BOT_SLOTS must be 0..4"
[[ $goal =~ ^([0-9]|[12][0-9]|30)$ ]] || fail "GOAL must be 0..30"
[[ $clock =~ ^(0|[1-9][0-9]{0,4})$ ]] && ((clock<=86400)) || fail "TIME_LIMIT must be 0..86400"
[[ $port =~ ^[1-9][0-9]{3,4}$ ]] && ((port>=1024 && port<=65535)) || fail "PORT must be 1024..65535"
[[ $enable_stats == 0 || $enable_stats == 1 ]] || fail "ENABLE_STATS must be 0 or 1"
if [[ $mode == FREEZE || $mode == INSTAFREEZE ]]; then
    if ((goal < 3)); then goal=3; fi
    clock=0
fi
[[ $switches =~ ^([0-9]|[12][0-9]|3[01])$ ]] || fail "SWITCHES must be 0..31"
if [[ $game == SurgeMode ]]; then switches=$((switches | 2)); fi
args=(-server "-ini:Engine:[ConsoleVariables]:GameplayDebugger.AutoCreateGameplayDebuggerManager=0" "-port=$port" -nullrhi -unattended -nosound -nop4 -NoSteam -stdout -FullStdOutLogOutput "-ArenaMaxPlayers=$slots")
if [[ $enable_stats == 1 ]]; then args+=(-ArenaStats); fi
if [[ -v HOST_RECEIPT ]]; then args+=("-ArenaHostReceipt=$HOST_RECEIPT"); fi
url="/Engine/Maps/Entry?game=/Script/ModArena.$game?Arena=$map?Mode=$mode?Profile=$profile?Switches=$switches?Target=$goal?TimeLimit=$clock"
case ${SCENARIO:-Game} in
    Game)
        url+="?Front=Room"
        if ((bot_slots > 0)); then
            url+="?BotSlots=$bot_slots"
        else
            args+=(-HumansOnly)
        fi ;;
    RoundProof) args+=(-NetProof -DmProof) ;;
    Reconnect) args+=(-NetProof -SessionStress) ;;
    *) fail "unsupported SCENARIO" ;;
esac
# Match the Launcher UE 5.9 Shipping client network changelist unless explicitly set to 0.
if [[ -n ${NETWORK_VERSION:-} && ${NETWORK_VERSION} != 0 ]]; then
    [[ $NETWORK_VERSION =~ ^[1-9][0-9]{0,9}$ ]] || fail "invalid NETWORK_VERSION"
    args+=("-networkversionoverride=$NETWORK_VERSION")
fi
if [[ ${1:-} == --check ]]; then printf '%s\n' "$url" "${args[@]}"; exit; fi
echo "ModArena Server starting: port=${port}/udp mode=${mode} arena=${map} profile=${profile} switches=${switches} slots=${slots} bots=${bot_slots} stats=${enable_stats} netver=${NETWORK_VERSION:-auto}"
exec ./ModArena/Binaries/Linux/ModArenaServer ModArena "$url" "${args[@]}"
