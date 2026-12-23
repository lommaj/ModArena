#requires -Version 7.4
# Current Pulse proofs include the authoritative surface and whether this is
# the first pellet in a fan. Older logs retain their original chip budgets.
function Test-BallisticContactFormat([string]$Text){
    $current=[regex]::Matches($Text,'PULSE_CONTACT action=(\w+) chips=(\d+) delay=([\d.]+) surface=([0-5]) first=([01])\b')
    if(!$current.Count){return $false}
    if($current.Count -ne [regex]::Matches($Text,'PULSE_CONTACT ').Count){throw 'Missing surface classification'}
    foreach($entry in $current){
        $name=$entry.Groups[1].Value
        $fan=$name -in 'fan','fold'
        $precision=$name -in 'needle','kite','saltprism','reach'
        $first=$entry.Groups[5].Value -eq '1'
        # Unknown surfaces carry at most dust. Pawns receive wound effects only.
        $expected=switch([int]$entry.Groups[4].Value){
            0 {0}
            1 {0}
            3 {if(!$first){0}elseif($precision){3}else{2}}
            5 {if($fan){1}else{6}}
            default {if($fan){1}elseif($precision){5}else{3}}
        }
        if((!$fan -and !$first) -or [int]$entry.Groups[2].Value -ne $expected){
            throw "Unexpected contact particles $($entry.Value)"
        }
    }
    return $true
}
