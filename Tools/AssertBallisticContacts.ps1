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

# The server still owns the hit. A posed tracer starts at the local rig,
# so its length cannot be inferred from the transmitted eye-to-hit distance.
function Test-BallisticGlint {
    param(
        [string]$Text, [System.Text.RegularExpressions.Match]$Trace,
        [System.Text.RegularExpressions.Match]$Draw,
        [double]$Path, [double]$Inset, [double]$Length
    )
    $afterTrace=$Trace.Index+$Trace.Length
    if($Text.IndexOf(' posed=1',$afterTrace,[StringComparison]::Ordinal) -ne $afterTrace){
        # Archived fixtures measured only the wire segment.
        return [math]::Abs($Path+$Inset+$Length-[double]$Trace.Groups[5].Value) -le .06
    }
    $vector='(-?\d+\.\d+(?:,-?\d+\.\d+){2})'
    $pattern=[regex]"\G origin=$vector begin=$vector end=$vector(?=\s|$)"
    $geometry=$pattern.Match($Text,$Draw.Index+$Draw.Length)
    if(!$geometry.Success){return $false}
    [double[]]$wire=$Trace.Groups[7].Value.Split(',')
    [double[]]$origin=$geometry.Groups[1].Value.Split(',')
    [double[]]$begin=$geometry.Groups[2].Value.Split(',')
    [double[]]$end=$geometry.Groups[3].Value.Split(',')
    if($wire.Count -ne 6){return $false}
    $rangeSq=$shiftSq=0.
    foreach($j in 0..2){
        $rangeSq+=[math]::Pow($wire[$j+3]-$origin[$j],2)
        $shiftSq+=[math]::Pow($wire[$j]-$origin[$j],2)
    }
    $range=[math]::Sqrt($rangeSq)
    if($shiftSq -gt 150.01*150.01 -or $range -le $Inset+$Length -or
       [math]::Abs($Path+$Inset+$Length-$range) -gt .06){return $false}
    foreach($j in 0..2){
        $hit=$wire[$j+3]
        $dir=($hit-$origin[$j])/$range
        if([math]::Abs($begin[$j]-($origin[$j]+$dir*($Inset+$Length*.5))) -gt .06 -or
           [math]::Abs($end[$j]-($hit-$dir*$Length*.5)) -gt .06){return $false}
    }
    return $true
}
