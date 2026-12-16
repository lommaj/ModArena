#!/bin/bash
# Check the generated URLs without starting a container or any game processes.
set -euo pipefail
cd "$(dirname "$0")"
unset MODE SCENARIO ARENA GOAL TIME_LIMIT SLOTS PROFILE SWITCHES NETWORK_VERSION
expect() {
    local expected=$1 valid
    shift
    valid=$(env "$@" bash entry.sh --check)
    [[ ${valid%%$'\n'*} == "/Engine/Maps/Entry?game=/Script/ModArena.$expected?Front=Room" &&
       $valid == *'-HumansOnly'* && $valid == *'-ArenaMaxPlayers=2'* ]] ||
        { echo "Unexpected mode output $valid" >&2; exit 1; }
}
reject() {
    local status=0
    env "$@" bash entry.sh --check >/dev/null 2>&1 || status=$?
    [[ $status == 64 ]] || { echo "Incorrect refusal $*" >&2; exit 1; }
}
for mode in DM TDM CTF FREEZE INSTAFREEZE INSTAGIB; do
    expect "ArenaMode?Arena=PumpHouse?Mode=$mode?Profile=Foundry?Switches=0?Target=0?TimeLimit=600" MODE="$mode"
done
expect 'SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Profile=Foundry?Switches=0?Target=2?TimeLimit=0' MODE=SALTRUN
expect 'SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Profile=Orbit?Switches=8?Target=2?TimeLimit=0' MODE=SALTRUN PROFILE=Orbit SWITCHES=8 ARENA=Saltworks GOAL=2
expect 'RelayMode?Arena=Sunlock?Mode=CTF?Profile=Foundry?Switches=0?Target=0?TimeLimit=600' MODE=RELAY
expect 'RelayMode?Arena=Cableworks?Mode=CTF?Profile=Orbit?Switches=3?Target=4?TimeLimit=0' MODE=RELAY ARENA=Cableworks PROFILE=Orbit GOAL=4 SWITCHES=3 TIME_LIMIT=0
expect 'SurgeMode?Arena=Conduit?Mode=DM?Profile=Surge?Switches=2?Target=0?TimeLimit=600' MODE=SURGE
expect 'SurgeMode?Arena=Conduit?Mode=DM?Profile=Surge?Switches=11?Target=2?TimeLimit=90' MODE=SURGE ARENA=Conduit PROFILE=Surge SWITCHES=9 GOAL=2 TIME_LIMIT=90
reject MODE=SALTRUN ARENA=Sunlock
reject MODE=SALTRUN GOAL=5
reject MODE=RELAY ARENA=PumpHouse
reject MODE=SURGE PROFILE=Foundry
reject MODE=DM PROFILE=Surge
reject MODE=DM ARENA=Saltworks
reject MODE=RELAY SCENARIO=RoundProof
reject MODE=SURGE SWITCHES=16
reject MODE=SALTRUN SLOTS=1
reject MODE=OTHER
echo 'PASS 12 room URLs and 10 invalid room configurations'
