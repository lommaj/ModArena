#requires -Version 7.4
# Read-only audit of TestGear -PulseLoss. Gameplay transactions and lifecycle
# stay strict in TestGear. The two independent unreliable RPCs may be absent,
# but their payloads must be intact, unique and in authoritative order.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Directory,
    [Parameter(Mandatory)][int]$OwnerId,
    [switch]$Circuit,[switch]$Burst
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
. "$PSScriptRoot/AssertBallisticContacts.ps1"
if($Circuit -and $Burst){throw 'Only the base catalog has synthetic bursts'}
$actions=if($Circuit){'duet','loop','vault','chorus','needle','nexus','bloom','wisp','crown'}else{'pulse','fan','burst','orbit','bounce','splash','channel','focus','field'}
$types=if($Circuit){'field','field','field','field','trace','pulse','field','field','field'}else{'trace','trace','trace','contact','field','field','arc','beam','field'}
$extraBatches=3*[int][bool]$Burst
$extraSounds=8*[int][bool]$Burst
$packetDrops=[ordered]@{}
$logs=@{}
foreach($peer in 'server','first','second'){
    $log=Get-Content -Raw -LiteralPath "$Directory\$peer.log"
    $logs[$peer]=$log
    foreach($setting in 'PktLag set to 60','PktLagVariance set to 15','PktLoss set to 5'){
        if($log -notmatch "LogNet: $setting\b"){throw "$peer missing $setting"}
    }
    # UNetConnection::CheckOutgoingPacketEmulation, VeryVerbose. Count actual
    # drops during play, not just requested settings or connection attempts.
    $live=[regex]::Match($log,'(?s)GEAR ready catalog=\w+.*?GEAR (?:server|owner|observer) passed')
    $packetDrops[$peer]=[regex]::Matches($live.Value,'LogNet: (?:VeryVerbose: )?Dropping outgoing packet at \d').Count
    if(!$packetDrops[$peer]){throw "$peer has no confirmed in-play outgoing packet loss"}
}
$server=$logs.server
if($server -match 'PULSE_(RECV|CANCEL|CONTACT|CLEAR|DRAW)|ACTION_(SOUND|DROP)|cloud=1'){throw 'Unexpected server presentation or cancellation'}
$approved=[regex]::Matches($server,'ACTION_APPROVED source=(\d+) action=(\w+) alt=([01])\b')
$audio=[regex]::Matches($server,'ACTION_BATCH count=(\d+)')
if($approved.Count -ne 9 -or $audio.Count -ne (9+[int][bool]$Burst) -or
    $audio.Count -ne [regex]::Matches($server,'ACTION_BATCH').Count){throw 'Missing server approvals or audio batches'}
foreach($slot in 0..8){
    $approval=$approved[$slot]
    $batch=$audio[$slot+[int][bool]$Burst]
    if($approval.Value -cne "ACTION_APPROVED source=$OwnerId action=$($actions[$slot]) alt=$([int]($Circuit -and $slot%2))" -or
        $batch.Value -ne 'ACTION_BATCH count=1' -or $batch.Index -lt $approval.Index -or
        ($slot -lt 8 -and $batch.Index -gt $approved[$slot+1].Index)){throw "Wrong server sound batch for slot $slot"}
}
$xyz='(-?\d+\.\d+(?:,-?\d+\.\d+){5})'
$sends=[regex]::Matches($server,"PULSE_SEND style=([0-8]) alt=([01]) distance=(\d+\.\d+) contact=([01]) dedicated=1 cloud=0 xyz=$xyz(?=\s|$)")
$batches=[regex]::Matches($server,'PULSE_BATCH count=(\d+) pending=(\d+)')
if(!$sends.Count -or $sends.Count -ne [regex]::Matches($server,'PULSE_SEND').Count -or
   $batches.Count -ne [regex]::Matches($server,'PULSE_BATCH').Count){throw 'Malformed host paths or batches'}
$overflow=[regex]::Matches($server,'PULSE_DROP full=48').Count
if($overflow -ne (4*[int][bool]$Burst) -or [regex]::Matches($server,'PULSE_DROP').Count -ne $overflow){throw 'Unexpected visual overflow'}
if($Burst){
    if(!$server.Contains('GEAR simultaneous paths=52 sounds=8') -or $audio[0].Value -ne 'ACTION_BATCH count=8' -or
        $audio[0].Index -gt $approved[0].Index){throw 'Missing simultaneous host cues'}
    foreach($i in 0..47){
        if($sends[$i].Groups[1].Value -ne '0' -or $sends[$i].Groups[4].Value -ne '0' -or
            [double]$sends[$i].Groups[3].Value -ne (100+$i)){throw "Wrong burst order at $i"}
    }
}
$batchSizes=@()
$submitted=$queued=0
foreach($batch in $batches){
    while($queued -lt $sends.Count -and $sends[$queued].Index -lt $batch.Index){$queued++}
    $pending=$queued-$submitted
    $size=[int]$batch.Groups[1].Value
    if($pending -notin 1..48 -or $pending -ne [int]$batch.Groups[2].Value -or $size -ne [math]::Min(16,$pending) -or
        ($batchSizes.Count -lt $extraBatches -and $pending -ne (48-$submitted))){throw "Wrong host queue after $submitted paths"}
    $batchSizes+=$size
    $submitted+=$size
}
if($submitted -ne $sends.Count){throw 'Unsubmitted host paths'}
foreach($send in $sends){
    if([int]$send.Groups[2].Value -ne [int]($Circuit -and ([int]$send.Groups[1].Value%2))){throw "Wrong alternate on $($send.Value)"}
}
if($Circuit){
    if([regex]::Matches($server,'PULSE_SEND style=4 alt=0').Count -ne 1 -or
       [regex]::Matches($server,'PULSE_SEND style=3 alt=1').Count -lt 1){throw 'Missing Needle or Chorus contacts'}
    if(!$server.Contains('GEAR Circuit key=2 remaining=10')){
        $types='trace','field','field','arc','trace','field','field','field','field'
        if([regex]::Matches($server,'PULSE_SEND style=0 alt=0').Count -ne 1 -or
           [regex]::Matches($server,'PULSE_SEND style=3 alt=1').Count -ne 1){throw 'Expected Duet and Chorus once each'}
    }elseif([regex]::Matches($server,'PULSE_SEND style=3 alt=1').Count -lt 3){throw 'Missing legacy Chorus contacts'}
}else{
    if([regex]::Matches($server,'PULSE_SEND style=1 alt=0').Count -ne 11 -or
        $server -notmatch 'PULSE_SEND style=3 alt=0 distance=[\d.]+ contact=0' -or
        $server -notmatch 'PULSE_SEND style=7 alt=0'){throw 'Missing Tide fan, open sweep or Prism'}
}

# Match the next entire multicast payload. Never realign inside a batch, even
# if a later contact in the same message has similar endpoints.
function Measure-PathBatch([int]$Start,[int]$Offset,[int]$Size){
    if($Offset+$Size -gt $events.Count){return -1}
    $worst=0.
    for($i=0;$i -lt $Size;$i++){
        $s=$sends[$Start+$i].Groups
        $r=$events[$Offset+$i].Groups
        $slot=[int]$s[1].Value
        if($r[1].Value -cne $actions[$slot] -or $r[2].Value -cne $types[$slot] -or
            $r[3].Value -ne $s[1].Value -or $r[4].Value -ne $s[2].Value -or
            [math]::Abs([double]$r[5].Value-[double]$s[3].Value) -gt .3 -or $r[6].Value -ne $s[4].Value){return -1}
        $a=$s[5].Value.Split(',')
        $b=$r[7].Value.Split(',')
        foreach($j in 0..5){$worst=[math]::Max($worst,[math]::Abs([double]$a[$j]-[double]$b[$j]))}
    }
    if($worst -gt .061){return -1}
    return $worst
}
$clients=foreach($peer in 'first','second'){
    $log=$logs[$peer]
    if($log -match 'PULSE_(SEND|BATCH|DROP|CANCEL)|ACTION_(BATCH|DROP|APPROVED)'){throw "Unexpected source on $peer"}
    $events=[regex]::Matches($log,"PULSE_RECV action=(\w+) type=(\w+) style=([0-8]) alt=([01]) distance=(\d+\.\d+) contact=([01]) reduced=0 xyz=$xyz(?=\s|$)")
    if(!$events.Count -or $events.Count -ne [regex]::Matches($log,'PULSE_RECV').Count){throw "Malformed or empty path log on $peer"}
    $start=$offset=$regular=$simultaneous=0
    $worst=0.
    $missed=@()
    $ordinary=@()
    for($i=0;$i -lt $batchSizes.Count;$i++){
        $size=$batchSizes[$i]
        $delta=Measure-PathBatch $start $offset $size
        if($delta -lt 0){$missed+=$i}
        else{
            $worst=[math]::Max($worst,$delta)
            if($i -lt $extraBatches){$simultaneous++}
            else{
                $regular++
                for($j=0;$j -lt $size;$j++){$ordinary+=$events[$offset+$j].Groups[1].Value}
            }
            $offset+=$size
        }
        $start+=$size
    }
    if($offset -ne $events.Count){throw "Unexpected, reordered, partial or divergent path on $peer at $offset"}
    if(2*$regular -lt ($batches.Count-$extraBatches) -or @($ordinary|Sort-Object -Unique).Count -lt 4 -or
        ($Burst -and !$simultaneous)){throw "Insufficient delivered visual coverage on $peer"}

    # Audio multicast is independent of the visual queue. Check source, owner
    # routing and articulation even if the corresponding visual was absent.
    $sounds=[regex]::Matches($log,'ACTION_SOUND source=(\d+) local=([01]) action=(\w+) alt=([01]) samples=(\d+)\b')
    if(!$sounds.Count -or $sounds.Count -ne [regex]::Matches($log,'ACTION_SOUND').Count){throw "Malformed or empty sound log on $peer"}
    $burstCount=0
    $played=@()
    $previous=-1
    foreach($sound in $sounds){
        $cue=$sound.Groups
        $id=[int]$cue[1].Value
        $slot=[array]::IndexOf($actions,$cue[3].Value)
        $samples=[int]$cue[5].Value
        if($slot -lt 0 -or $samples -lt 1800 -or $samples -gt 12000){throw "Unknown or empty clip on $peer"}
        if($id -eq $OwnerId){
            if($slot -le $previous -or [int]$cue[2].Value -ne [int]($peer -eq 'first') -or
                [int]$cue[4].Value -ne [int]($Circuit -and $slot%2)){throw "Incorrect or duplicated action sound on $peer at $slot"}
            $previous=$slot
            $played+=$actions[$slot]
        }elseif($Burst -and !$played.Count -and $id -eq (90001+$burstCount) -and $slot -eq $burstCount -and
                $cue[2].Value -eq '0' -and $cue[4].Value -eq '0'){$burstCount++}
        else{throw "Wrong sound source or burst order on $peer at $id"}
    }
    if($burstCount -notin 0,$extraSounds -or $played.Count -lt 5){throw "Partial simultaneous audio or insufficient ordinary sound coverage on $peer"}
    # Each delivered cue must produce all of its geometry. Short trace marks
    # travel between inset endpoints. Arc and Prism each use a procedural mesh.
    $rails=$arcs=$expectedSpans=$expectedMoving=0
    $traces=@()
    foreach($event in $events){
        switch($event.Groups[2].Value){
            'beam' {$rails++}
            'arc' {if($event.Groups[1].Value -eq 'chorus'){$expectedSpans+=16}else{$arcs++}}
            'contact' {$expectedMoving+=2}
            'trace' {
                if($event.Groups[1].Value -eq 'needle' -and $types[0] -eq 'trace'){$expectedSpans+=2}else{$expectedMoving++}
                if($event.Groups[6].Value -eq '1'){$traces+=$event}
            }
            'pulse' {$expectedMoving+=switch($event.Groups[1].Value){'burst'{3} 'nexus'{5} default{1}}}
        }
    }
    if([regex]::Matches($log,'BEAM_DRAW rail=1 length=[\d.]+ valid=1').Count -ne $rails -or
       [regex]::Matches($log,'BEAM_DRAW rail=0 length=[\d.]+ valid=1').Count -ne $arcs -or
       [regex]::Matches($log,'BEAM_DRAW').Count -ne ($rails+$arcs)){throw "Wrong animated beam count on $peer"}
    $marks=[regex]::Matches($log,'PULSE_DRAW span=([01]) length=(\d+\.\d+) path=(\d+\.\d+) valid=1\b')
    $spans=@($marks|Where-Object {$_.Groups[1].Value -eq '1'}).Count
    if($marks.Count -ne [regex]::Matches($log,'PULSE_DRAW').Count -or $spans -ne $expectedSpans -or
        $marks.Count-$spans -ne $expectedMoving){throw "Wrong registered geometry count or style on $peer"}
    $chips=[regex]::Matches($log,'PULSE_CONTACT action=(pulse|burst|fan|needle|duet) chips=(\d) delay=(\d+\.\d+)')
    $compact=Test-BallisticContactFormat $log
    $inset=if($compact){72.0}else{0.0}
    if($chips.Count -ne $traces.Count -or $chips.Count -ne [regex]::Matches($log,'PULSE_CONTACT').Count){throw "Wrong contact count on $peer"}
    $matched=[Collections.Generic.HashSet[int]]::new()
    foreach($trace in $traces){
        $distance=[double]$trace.Groups[5].Value
        $fan=$trace.Groups[1].Value -eq 'fan'
        $length=if($compact){if($fan){4.0}else{9.0}}elseif($fan){18.0}else{34.0}
        $limit=[math]::Min(($distance-$inset)*.22,$length)
        $chip=$chips[$traces.IndexOf($trace)]
        if($trace.Groups[1].Value -eq 'needle' -and $types[0] -eq 'trace'){
            if($chip.Groups[1].Value -ne 'needle' -or (!$compact -and [int]$chip.Groups[2].Value -ne 4) -or
               [double]$chip.Groups[3].Value -ne 0){throw "Incorrect Needle impact on $peer"}
            continue
        }
        $glints=@($marks|Where-Object {$_.Groups[1].Value -eq '0' -and [double]$_.Groups[2].Value -le $limit -and
            !$matched.Contains($_.Index) -and (Test-BallisticGlint $log $trace $_ ([double]$_.Groups[3].Value) $inset $limit)} | Select-Object -First 1)
        if($glints.Count){[void]$matched.Add($glints[0].Index)}
        $travel=[math]::Clamp((.018+$distance*.000014),.024,.062)
        if($distance -le 500 -or $glints.Count -ne 1 -or $chip.Groups[1].Value -cne $trace.Groups[1].Value -or
            (!$compact -and [int]$chip.Groups[2].Value -ne $(if($fan){2}else{4})) -or
            [math]::Abs([double]$chip.Groups[3].Value-$travel) -gt .00006){throw "Incorrect short trace or contact styling on $peer"}
    }
    $clear=[regex]::Matches($log,'PULSE_CLEAR visible=0 pool=(\d+) stop=[01]')
    if(!$clear.Count -or $clear.Count -ne [regex]::Matches($log,'PULSE_CLEAR').Count -or
        $clear[-1].Index -lt $events[-1].Index -or ($marks.Count -and $clear[-1].Index -lt $marks[-1].Index)){throw "Incomplete retirement on $peer"}
    $pool=($clear|ForEach-Object {[int]$_.Groups[1].Value}|Measure-Object -Maximum).Maximum
    if($pool -lt 1 -or $pool -gt 96){throw "Unexpected pool size on $peer"}
    [pscustomobject]@{peer=$peer;paths=$events.Count;omittedBatchIndices=$missed;omittedPaths=$sends.Count-$events.Count
        ordinaryPaths=$ordinary;maxCoordinateErrorCm=[math]::Round($worst,4);sounds=$sounds.Count;simultaneousSounds=$burstCount
        omittedActions=@($actions|Where-Object {$_ -cnotin $played});spans=$spans;glints=$traces.Count;pool=$pool}
}
[pscustomobject]@{lagMs=60;varianceMs=15;lossPercent=5;outgoingPacketsDropped=$packetDrops;sentPaths=$sends.Count
    pathBatchSizes=$batchSizes;serverOverflow=$overflow;sentSounds=9+$extraSounds;clients=$clients}
