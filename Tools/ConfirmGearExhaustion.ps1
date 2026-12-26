#requires -Version 7.4
# Offline replay is read-only. The live caller supplies its verified module
# hash to save a summary alongside the three isolated process logs.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Directory,[switch]$Circuit,
      [ValidatePattern('^[0-9a-fA-F]{64}$')][string]$ModuleHash)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=(Resolve-Path -LiteralPath $Directory).Path
if($Circuit){
    $catalog='circuit'
    $actions='duet','loop','vault','chorus','needle','nexus','bloom','wisp','crown','impacthammer','minigun','translocator'
    # Independent stock contract. Hammer and Translocator are permanent.
    $counts=-1,24,24,45,14,24,16,16,1,-1,60,-1
    $altCost=0,2,3,1,1,2,2,2,1,0,1,0
    $slots=0,8,1,2,3,4,5,6,7,8,9,10,11
}else{
    $catalog='arena'
    $actions='pulse','fan','burst','orbit','bounce','splash','channel','focus','field'
    $counts=-1,16,80,-1,10,12,100,10,40
    $slots=0..8
}
# Construct an independent ledger using the published stock reserves.
$checks=[Collections.Generic.List[object]]::new()
$uses=[Collections.Generic.List[string]]::new()
$ledger=[Collections.Generic.List[string]]::new()
function Add-Check([string]$Action){
    $active=if($Action -in 'ready','pickup','empty','death','spawn'){0}else{$slot}
    if($Action -in 'up','down'){
        $index=[array]::IndexOf($wheel,$checks[$checks.Count-1].active)
        if($index -lt 0){throw 'Invalid wheel origin'}
        $direction=if($Action -eq 'up'){1}else{-1}
        $active=$wheel[($index+$direction+$wheel.Count)%$wheel.Count]
    }
    $checks.Add([pscustomobject]@{step=$checks.Count;op=$Action;slot=$slot;active=$active;reserve=$left})
    if($Action -in 'main','alt'){
        $uses.Add("action=$($actions[$slot]) alt=$([int]($Action -eq 'alt'))")
        $ledger.Add("gear.use $slot")
    }
}
$slot=0
$left=-1
Add-Check ready
for($row=0;$row -lt $slots.Count;++$row){
    $slot=$slots[$row]
    $left=$counts[$slot]
    $wheel=if($Circuit){@(0,9,11,$slot) | Sort-Object -Unique}else{@(0,$slot)}
    if($slot){
        if(!$Circuit -or $slot -notin 9,11){
            $ledger.Add("pickup.gear $slot")
            Add-Check pickup
        }
        'direct','up','down' | ForEach-Object {Add-Check $_}
    }
    if($left -lt 0){
        Add-Check main
        if($Circuit){Add-Check alt}else{Add-Check main}
        if(!$Circuit -or $slot -ne 11){Add-Check main}
    }else{
        if(!$Circuit){
            foreach($i in 1..$counts[$slot]){
                --$left
                Add-Check main
            }
        }elseif($slot -eq 8){
            $left=0
            if($row -eq 1){Add-Check main}else{Add-Check alt}
        }else{
            --$left
            Add-Check main
            $cost=$altCost[$slot]
            $shots=[Math]::Floor(($left-1)/$cost)
            for($j=0;$j -lt $shots;++$j){$left-=$cost;Add-Check alt}
            if($cost -gt 1){
                if($left -le 0 -or $left -ge $cost){throw "Invalid refusal at slot $slot"}
                Add-Check short
            }
            while($left -gt 0){--$left;Add-Check main}
        }
        'empty','down','up','direct' | ForEach-Object {Add-Check $_}
    }
    $left=if(!$slot -or ($Circuit -and $slot -in 9,11)){-1}else{0}
    Add-Check death
    Add-Check spawn
    $ledger.Add('impact.damage 100')
    $ledger.Add("score.deaths $($row+1)")
    $ledger.Add("participant.spawn $($row+2)")
}

if($Circuit){
    foreach($name in $actions){
        foreach($kind in 0,1){
            if(!$uses.Contains("action=$name alt=$kind")){throw "Missing trigger $kind for $name"}
        }
    }
}

function Read-ExhaustLog([string]$Path){
    $stream=[IO.File]::Open($Path,'Open','Read',[IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try{
        $reader=[IO.StreamReader]::new($stream)
        try{return $reader.ReadToEnd()}finally{$reader.Dispose()}
    }finally{$stream.Dispose()}
}
$streams=@(Get-ChildItem -LiteralPath "$root\server" -File -Recurse -Filter '*.jsonl')
if($streams.Count -ne 1){throw 'Expected one authority ledger'}
$until=(Get-Date).AddSeconds(5)
do{
    $events=@((Read-ExhaustLog $streams[0].FullName) -split '\r?\n' | Where-Object { $_.EndsWith('}') } | ConvertFrom-Json)
    if(@($events | Where-Object event -eq 'participant.spawn').Count -ge $slots.Count+2){break}
    Start-Sleep -Milliseconds 100
}while((Get-Date) -lt $until)
$joined=@($events | Where-Object event -eq 'participant.join')
if($joined.Count -ne 2 -or $joined[0].actor -eq $joined[1].actor){throw 'Expected owner and observer'}
$owner=$joined[0].actor
$observer=$joined[1].actor
$seq=0
$records=[Collections.Generic.List[string]]::new()
foreach($e in $events){
    if($e.session -cne $streams[0].BaseName -or $e.seq -ne (++$seq) -or $e.map -cne 'PumpHouse' -or $e.version -ne 1){
        throw "Unexpected ledger envelope at $seq"
    }
    if($e.event -in 'participant.leave','score.frags','round.win','pickup.armor','round.close'){throw "Unexpected $($e.event)"}
    if($e.event -eq 'participant.spawn' -and $e.value -eq 1){continue}
    if($e.event -notin 'pickup.gear','gear.use','impact.damage','score.deaths','participant.spawn'){continue}
    if($e.actor -ne $owner){throw "Observer modified the trial at $seq"}
    $records.Add("$($e.event) $($e.value)")
}
if(($records -join ',') -cne ($ledger -join ',')){throw "Action, pickup or death ledger mismatch ($($records.Count)/$($ledger.Count))"}
$roles=[ordered]@{server='server';first='owner';second='observer'}
foreach($peer in $roles.Keys){
    $role=$roles[$peer]
    $body=Read-ExhaustLog "$root\$peer.log"
    if(!$body.Contains("GEAR ready catalog=$catalog") -or !$body.Contains("GEAR $role passed") -or
        $body -match 'GEAR failed|ACTION_DROP|Fatal error|Ensure condition failed|COLLECTOR procedural fallback'){
        throw "Invalid or incomplete $role trial"
    }
    $rows=[regex]::Matches($body,'EXHAUST [^\r\n]+')
    if($rows.Count -ne $checks.Count){throw "Expected $($checks.Count) checkpoints on $role, found $($rows.Count)"}
    foreach($check in $checks){
        $reserve=if($peer -eq 'second'){-2}else{$check.reserve}
        $expected="EXHAUST $role n=$($check.step) op=$($check.op) slot=$($check.slot) active=$($check.active) reserve=$reserve actor=$owner"
        $actual=$rows[$check.step].Value.TrimEnd()
        if($actual -cne $expected){throw "Expected $expected, got $actual"}
    }
    $sounds=[regex]::Matches($body,'ACTION_SOUND [^\r\n]+')
    if($peer -eq 'server'){
        $batches=[regex]::Matches($body,'ACTION_BATCH count=(\d+)')
        if($sounds.Count -or $batches.Count -ne $uses.Count -or $body.Contains('ROOK dressed')){throw 'Wrong server batches or presentation'}
        foreach($batch in $batches){if($batch.Groups[1].Value -ne '1'){throw 'Unexpected action batch size'}}
        continue
    }
    if($sounds.Count -ne $uses.Count){throw "Expected $($uses.Count) cues on $role, got $($sounds.Count)"}
    foreach($i in 0..($uses.Count-1)){
        $cue="ACTION_SOUND source=$owner local=$([int]($peer -eq 'first')) $($uses[$i]) samples="
        if(!$sounds[$i].Value.StartsWith($cue,[StringComparison]::Ordinal) -or $sounds[$i].Value -notmatch 'samples=[1-9]\d*\s*$'){
            throw "Wrong cue on $role at index $i. Expected $cue, got $($sounds[$i].Value)"
        }
    }
}
$report=[ordered]@{catalog=$catalog;session=$streams[0].BaseName;owner=$owner;observer=$observer;
    checks=$checks.Count;uses=$uses.Count;deaths=$slots.Count;respawns=$slots.Count;
    empty=@($checks | Where-Object op -eq empty).Count;short=@($checks | Where-Object op -eq short).Count;
    slots=$slots;charges=$counts;actions=$actions}
if($ModuleHash){
    $report.sha256=$ModuleHash
    $report | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$root\report.json"
}
Write-Host "PASS $catalog $($checks.Count) checks per peer, $($uses.Count) accepted uses and cues per client, $($report.empty) empty returns, $($report.short) alternate refusals and $($slots.Count) respawns."
