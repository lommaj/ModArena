#!/bin/bash
# Exercise the packaged launcher argument parser only. No Docker or server.
set -euo pipefail
cd "$(dirname "$0")/.."
check(){ env -i PATH="$PATH" "$@" bash Deploy/Docker/entry.sh --check; }
refuse(){
    local status=0
    check "$@" >/dev/null 2>&1 || status=$?
    [[ $status == 64 ]] || { echo "Unexpected result $status from $*" >&2; exit 1; }
}
a=$(printf '%064d' 1)
b=$(printf '%064d' 2)
chain="$a,$b,$b,$a"
args=(MODARENA_COMMUNITY=receipts-v1 COMMUNITY_ID=Drift HOST_RECEIPT="$chain")
for mode in DM TDM CTF; do
    lines=$(check "${args[@]}" MODE="$mode")
    grep -Fxq -- "-ArenaHostReceipt=$chain" <<<"$lines"
    grep -Fq -- "?Mode=$mode?Profile=Community_Drift?Switches=0?" <<<"$lines"
    grep -Fxq -- '-HumansOnly' <<<"$lines"
done
plain=$(check PROFILE=Orbit)
grep -Fq '?Profile=Orbit?' <<<"$plain"
if grep -Fq 'ArenaHostReceipt' <<<"$plain"; then exit 1; fi
refuse COMMUNITY_ID=Drift HOST_RECEIPT="$a"
refuse MODARENA_COMMUNITY=receipts-v1 COMMUNITY_ID=Drift
refuse MODARENA_COMMUNITY=receipts-v1 HOST_RECEIPT="$a"
for id in '' '../Drift' '-bad?Mode=DM' 'COM4' 'FOUNDRY' 'Community_X' 'A,b'; do
    refuse "${args[@]}" COMMUNITY_ID="$id"
done
for pin in '' "$chain,$a" "$a," "$a?Game=x" "${a}x" "$(printf 'B%.0s' {1..64})"; do
    refuse "${args[@]}" HOST_RECEIPT="$pin"
done
for mode in INSTAFREEZE FREEZE INSTAGIB SALTRUN SURGE RELAY CIRCUIT; do
    refuse "${args[@]}" MODE="$mode" MODARENA_CONVERSIONS=SALTRUN,RELAY,SURGE,CIRCUIT
done
refuse "${args[@]}" PROFILE=Orbit
refuse "${args[@]}" SCENARIO=Reconnect
glyph=(MODARENA_COMMUNITY=receipts-v1 COMMUNITY_ID=GlyphDuel HOST_RECEIPT="$a" MODARENA_ART=glyphs-v1 COMMUNITY_ART=glyphs-v1)
tempo=("${glyph[@]}" COMMUNITY_ID=TempoDuel MODARENA_RESOURCES=charges-v1 COMMUNITY_RESOURCES=charges-v1)
for mode in DM TDM CTF; do
    old=$(check "${glyph[@]}" MODE="$mode")
    grep -Fq -- "?Mode=$mode?Profile=Community_GlyphDuel?" <<<"$old"
    lines=$(check "${tempo[@]}" MODE="$mode")
    # Only the recipe ID changes. No raw art, charges or timers go into game arguments.
    [[ $lines == "${old/GlyphDuel/TempoDuel}" ]]
done
cadence=("${tempo[@]}" COMMUNITY_ID=CadenceDuel MODARENA_INTERVALS=intervals-v1 COMMUNITY_INTERVALS=intervals-v1)
for mode in DM TDM CTF; do
    lines=$(check "${cadence[@]}" MODE="$mode")
    grep -Fq -- "?Mode=$mode?Profile=Community_CadenceDuel?" <<<"$lines"
done
refuse "${cadence[@]}" MODARENA_INTERVALS=none
refuse "${cadence[@]}" COMMUNITY_INTERVALS=bad
refuse "${glyph[@]}" MODARENA_INTERVALS=intervals-v1 COMMUNITY_INTERVALS=intervals-v1
refuse COMMUNITY_INTERVALS=intervals-v1
refuse COMMUNITY_RESOURCES=charges-v1
refuse "${glyph[@]}" COMMUNITY_RESOURCES=charges-v1
refuse "${args[@]}" MODARENA_RESOURCES=charges-v1 COMMUNITY_RESOURCES=charges-v1
refuse "${tempo[@]}" COMMUNITY_RESOURCES=none
refuse "${tempo[@]}" MODARENA_RESOURCES=none
refuse "${tempo[@]}" COMMUNITY_ART=none
refuse "${tempo[@]}" MODARENA_ART=none
refuse "${tempo[@]}" MODE=RELAY
echo 'PASS three community playlists, default profiles, API 3 artwork, API 4 resources, API 5 intervals and invalid environment cases'
