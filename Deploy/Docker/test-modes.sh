#!/bin/bash
# Check the generated URLs without starting a container or any game processes.
set -euo pipefail
cd "$(dirname "$0")"
unset MODE SCENARIO ARENA GOAL TIME_LIMIT SLOTS BOT_SLOTS PORT ENABLE_STATS PROFILE SWITCHES NETWORK_VERSION MODARENA_CONVERSIONS MODARENA_SERIES
accepted=0
rejected=0
expect() {
    ((accepted+=1))
    local expected=$1 valid
    shift
    valid=$(env SLOTS=2 "$@" bash entry.sh --check)
    [[ ${valid%%$'\n'*} == "/Engine/Maps/Entry?game=/Script/ModArena.$expected?Front=Room" &&
       $valid == *'-HumansOnly'* && $valid == *'-ArenaMaxPlayers=2'* ]] ||
        { echo "Unexpected mode output $valid" >&2; exit 1; }
}
expect_bots() {
    ((accepted+=1))
    local expected=$1 valid
    shift
    valid=$(env "$@" bash entry.sh --check)
    [[ ${valid%%$'\n'*} == "/Engine/Maps/Entry?game=/Script/ModArena.$expected" &&
       $valid != *'-HumansOnly'* ]] ||
        { echo "Unexpected bot mode output $valid" >&2; exit 1; }
}
reject() {
    ((rejected+=1))
    local status=0
    env "$@" bash entry.sh --check >/dev/null 2>&1 || status=$?
    [[ $status == 64 ]] || { echo "Incorrect refusal $*" >&2; exit 1; }
}
for mode in DM TDM INSTAGIB; do
    expect "ArenaMode?Arena=PumpHouse?Mode=$mode?Profile=Foundry?Switches=0?Target=0?TimeLimit=600" MODE="$mode"
done
for mode in FREEZE INSTAFREEZE; do
    expect "ArenaMode?Arena=PumpHouse?Mode=$mode?Profile=Foundry?Switches=0?Target=3?TimeLimit=0" MODE="$mode"
done
expect "ArenaMode?Arena=2Fort?Mode=CTF?Profile=Foundry?Switches=0?Target=0?TimeLimit=600" MODE=CTF ARENA=2Fort
expect "ArenaMode?Arena=2Fort?Mode=CTF?Profile=Foundry?Switches=0?Target=0?TimeLimit=600" MODE=CTF ARENA=Sunlock
expect "ArenaMode?Arena=2Fort?Mode=INSTAFREEZECTF?Profile=Foundry?Switches=16?Target=0?TimeLimit=600" MODE=INSTAFREEZECTF SWITCHES=16
expect "ArenaMode?Arena=Orbital?Mode=DM?Profile=Foundry?Switches=16?Target=15?TimeLimit=600" MODE=DM ARENA=Orbital SWITCHES=16 GOAL=15
expect_bots "ArenaMode?Arena=Orbital?Mode=DM?Profile=Foundry?Switches=16?Target=15?TimeLimit=600?Front=Room?BotSlots=4" MODE=DM ARENA=Orbital SWITCHES=16 GOAL=15 BOT_SLOTS=4
expect 'SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Profile=Foundry?Switches=0?Target=2?TimeLimit=0' MODE=SALTRUN
expect 'SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Profile=Orbit?Switches=8?Target=2?TimeLimit=0' MODE=SALTRUN PROFILE=Orbit SWITCHES=8 ARENA=Saltworks GOAL=2
expect 'RelayMode?Arena=2Fort?Mode=CTF?Profile=Foundry?Switches=0?Target=0?TimeLimit=600' MODE=RELAY
expect 'RelayMode?Arena=2Fort?Mode=CTF?Profile=Orbit?Switches=3?Target=4?TimeLimit=0' MODE=RELAY ARENA=Cableworks PROFILE=Orbit GOAL=4 SWITCHES=3 TIME_LIMIT=0
expect 'SurgeMode?Arena=Conduit?Mode=DM?Profile=Surge?Switches=2?Target=0?TimeLimit=600' MODE=SURGE
expect 'SurgeMode?Arena=Conduit?Mode=DM?Profile=Surge?Switches=11?Target=2?TimeLimit=90' MODE=SURGE ARENA=Conduit PROFILE=Surge SWITCHES=9 GOAL=2 TIME_LIMIT=90
circuit='MODARENA_CONVERSIONS=SALTRUN,RELAY,SURGE,CIRCUIT'
expect 'CircuitMode?Arena=PumpHouse?Mode=DM?Profile=Foundry?Switches=0?Target=0?TimeLimit=600' "$circuit" MODE=CIRCUIT
expect 'CircuitMode?Arena=Orbital?Mode=DM?Profile=Foundry?Switches=16?Target=15?TimeLimit=600' "$circuit" MODE=CIRCUIT ARENA=Orbital SWITCHES=16 GOAL=15
expect 'CircuitMode?Arena=Spillway?Mode=DM?Profile=Foundry?Switches=31?Target=30?TimeLimit=0' "$circuit" MODE=CIRCUIT ARENA=Spillway GOAL=30 TIME_LIMIT=0 SWITCHES=31
expect 'ArenaMode?Arena=PumpHouse?Mode=DM?Profile=Foundry?Switches=0?Target=0?TimeLimit=600' "$circuit"
reject MODE=CIRCUIT
reject MODE=CIRCUIT MODARENA_CONVERSIONS=SALTRUN,RELAY,SURGE
reject MODE=CIRCUIT MODARENA_CONVERSIONS=CIRCUIT
reject MODE=CIRCUIT "$circuit" PROFILE=Orbit
reject MODE=CIRCUIT "$circuit" PROFILE=Surge
reject MODE=CIRCUIT "$circuit" ARENA=2Fort
reject MODE=CIRCUIT "$circuit" ARENA=Saltworks
reject MODE=CIRCUIT "$circuit" SCENARIO=RoundProof
reject MODE=SALTRUN ARENA=2Fort
reject MODE=SALTRUN GOAL=3
reject MODE=SALTRUN GOAL=3 MODARENA_SERIES=unknown
reject MODE=SALTRUN GOAL=03 MODARENA_SERIES=overtime-v1
reject MODE=SALTRUN GOAL=4 MODARENA_SERIES=overtime-v1
expect 'SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Profile=Foundry?Switches=0?Target=3?TimeLimit=0' MODE=SALTRUN GOAL=3 MODARENA_SERIES=overtime-v1
expect 'SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Profile=Foundry?Switches=0?Target=2?TimeLimit=0' MODE=SALTRUN MODARENA_SERIES=overtime-v1
reject MODE=SALTRUN GOAL=5
reject MODE=RELAY ARENA=PumpHouse
reject MODE=SURGE PROFILE=Foundry
reject MODE=DM PROFILE=Surge
reject MODE=DM ARENA=Saltworks
reject MODE=CTF ARENA=Orbital
reject MODE=INSTAFREEZECTF ARENA=PumpHouse
reject MODE=RELAY SCENARIO=RoundProof
reject MODE=SURGE SWITCHES=32
reject MODE=DM BOT_SLOTS=5
reject MODE=SALTRUN SLOTS=1
reject MODE=OTHER
echo "PASS $accepted room URLs and $rejected invalid room configurations"
