#requires -Version 7.4
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Directory,[switch]$Circuit,[switch]$Delay,[switch]$Burst)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
. "$PSScriptRoot/AssertBallisticContacts.ps1"
$actions=if($Circuit){'duet','loop','vault','chorus','needle','nexus','bloom','wisp','crown'}else{'pulse','fan','burst','orbit','bounce','splash','channel','focus','field'}
$types=if($Circuit){'field','field','field','field','trace','pulse','field','field','field'}else{'trace','trace','trace','contact','field','field','arc','beam','field'}
$server=Get-Content -Raw -LiteralPath "$Directory\server.log"
# The editor route exercises alternate fire on odd internal slots.
# Keep archived 1.0.0 logs readable with their original path expectations.
$currentCircuit=$Circuit -and !$server.Contains('GEAR Circuit key=2 remaining=10')
if($currentCircuit){$types='trace','field','field','arc','trace','field','field','field','field'}
if($server.Contains('LogNet: PktLag set to 60') -ne [bool]$Delay -or
   $server.Contains('LogNet: PktLagVariance set to 15') -ne [bool]$Delay){throw "Unexpected host packet settings in $Directory"}
$sends=[regex]::Matches($server,'PULSE_SEND style=(\d+) alt=(\d) distance=([\d.]+) contact=(\d) dedicated=1 cloud=0 xyz=([-\d.,]+)')
if(!$sends.Count -or $sends.Count -ne [regex]::Matches($server,'PULSE_SEND').Count -or $server -match 'PULSE_DRAW|PULSE_RECV|cloud=1'){throw "Bad send log in $Directory"}
$batches=[regex]::Matches($server,'PULSE_BATCH count=(\d+) pending=(\d+)')
$submitted=($batches|ForEach-Object {[int]$_.Groups[1].Value}|Measure-Object -Sum).Sum
if($submitted -ne $sends.Count -or $server -match 'PULSE_CANCEL'){throw 'Host did not submit every accepted path'}
$drops=[regex]::Matches($server,'PULSE_DROP full=48').Count
if($Burst){
    if($drops -ne 4 -or !$server.Contains('GEAR simultaneous paths=52 sounds=8') -or !$server.Contains('ACTION_BATCH count=8')){
        throw 'Simultaneous cue cap or audio batch failed'
    }
    foreach($pending in 48,32,16){
        if(!$server.Contains("PULSE_BATCH count=16 pending=$pending")){throw "Missing batch with $pending pending"}
    }
    foreach($index in 0..47){
        if([double]$sends[$index].Groups[3].Value -ne (100+$index)){throw 'Host changed simultaneous path order'}
    }
}elseif($drops){throw "Unexpected host overflow"}
if($Circuit){
    if([regex]::Matches($server,'PULSE_SEND style=4 alt=0').Count -ne 1 -or
        [regex]::Matches($server,'PULSE_SEND style=3 alt=1').Count -lt $(if($currentCircuit){1}else{3})){throw 'Missing Needle or Chorus contacts'}
    if($currentCircuit -and ([regex]::Matches($server,'PULSE_SEND style=0 alt=0').Count -ne 1 -or
        [regex]::Matches($server,'PULSE_SEND style=3 alt=1').Count -ne 1)){throw 'Expected one Duet trace and one Chorus shaft'}
}else{
    if([regex]::Matches($server,'PULSE_SEND style=1 alt=0').Count -ne 11 -or
        $server -notmatch 'PULSE_SEND style=3 alt=0 distance=[\d.]+ contact=0' -or
        $server -notmatch 'PULSE_SEND style=7 alt=0'){throw 'Missing Tide fan, open sweep or Prism'}
}
$results=foreach($peer in 'first','second'){
    $log=Get-Content -Raw -LiteralPath "$Directory\$peer.log"
    $events=[regex]::Matches($log,'PULSE_RECV action=(\w+) type=(\w+) style=(\d+) alt=(\d) distance=([\d.]+) contact=(\d) reduced=0 xyz=([-\d.,]+)')
    if($events.Count -ne $sends.Count -or $events.Count -ne [regex]::Matches($log,'PULSE_RECV').Count -or
       $log.Contains('LogNet: PktLag set to 60') -ne [bool]$Delay -or
       $log.Contains('LogNet: PktLagVariance set to 15') -ne [bool]$Delay -or $log -match 'PULSE_SEND|PULSE_DRAW .*valid=0|PULSE_CLEAR visible=[1-9]'){
        throw "$peer received $($events.Count) of $($sends.Count) paths or used the wrong settings in $Directory"
    }
    $worst=0.
    for($i=0;$i -lt $sends.Count;$i++){
        $s=$sends[$i].Groups
        $r=$events[$i].Groups
        $slot=[int]$s[1].Value
        if($r[1].Value -cne $actions[$slot] -or $r[2].Value -cne $types[$slot] -or
           $r[3].Value -ne $s[1].Value -or $r[4].Value -ne $s[2].Value -or
           [math]::Abs([double]$r[5].Value-[double]$s[3].Value) -gt .3 -or $r[6].Value -ne $s[4].Value){
            throw "Wrong event $i on $peer in $Directory"
        }
        $a=$s[5].Value.Split(',')
        $b=$r[7].Value.Split(',')
        if($a.Count -ne 6 -or $b.Count -ne 6){throw "Missing endpoint coordinates on $peer"}
        foreach($j in 0..5){
            $worst=[math]::Max($worst,[math]::Abs([double]$a[$j]-[double]$b[$j]))
        }
    }
    if($worst -gt .061){throw "Position diverged by $worst cm on $peer"}
    $last=[regex]::Matches($log,'PULSE_CLEAR visible=0 pool=(\d+) stop=\d')
    if(!$last.Count -or $last[-1].Index -lt $events[-1].Index){throw "Missing cleanup on $peer"}
    $maxPool=($last|ForEach-Object {[int]$_.Groups[1].Value}|Measure-Object -Maximum).Maximum
    if($maxPool -gt 96){throw "Pool grew too large on $peer"}
    $chips=[regex]::Matches($log,'PULSE_CONTACT action=(pulse|burst|fan|needle|duet) chips=(\d) delay=([\d.]+)')
    $compact=Test-BallisticContactFormat $log
    $traces=@($events|Where-Object {$_.Groups[2].Value -eq 'trace'})
    $contacts=@($traces|Where-Object {$_.Groups[6].Value -eq '1'})
    if($chips.Count -ne $contacts.Count -or ($chips|ForEach-Object {$_.Groups[1].Value}) -join ',' -cne
        (($contacts|ForEach-Object {$_.Groups[1].Value}) -join ',')){throw "Wrong contact count or type on $peer"}
    $spans=[regex]::Matches($log,'PULSE_DRAW span=1').Count
    $glints=[regex]::Matches($log,'PULSE_DRAW span=0 length=([\d.]+) path=([\d.]+) valid=1')
    # Match each long trace to its own inset path. The mark shrinks in flight.
    $inset=if($compact){72.0}else{0.0}
    $long=@($traces|Where-Object {
        $fan=$_.Groups[1].Value -eq 'fan'
        $minimum=if($compact){if($fan){576.0}else{581.0}}elseif($fan){518.0}else{534.0}
        [double]$_.Groups[5].Value -gt $minimum -and !($currentCircuit -and $_.Groups[1].Value -eq 'needle')
    })
    $moving=@($glints|Where-Object {[double]$_.Groups[2].Value -gt 500})
    $expected=$long.Count
    if($moving.Count -ne $expected){throw "Wrong moving trace count on $peer"}
    for($k=0;$k -lt $expected;$k++){
        $distance=[double]$long[$k].Groups[5].Value
        $fan=$long[$k].Groups[1].Value -eq 'fan'
        $length=if($compact){if($fan){4.0}else{9.0}}elseif($fan){18.0}else{34.0}
        $extent=[double]$moving[$k].Groups[1].Value
        if($extent -le 0 -or $extent -gt $length -or
           !(Test-BallisticGlint $log $long[$k] $moving[$k] ([double]$moving[$k].Groups[2].Value) $inset $length)){
            throw "Incorrect moving trace length or endpoint on $peer at $k"
        }
    }
    foreach($kind in 0,1){
        $type=if($kind){'beam'}else{'arc'}
        $expectedBeams=@($events | Where-Object {$_.Groups[2].Value -eq $type -and $_.Groups[1].Value -ne 'chorus'}).Count
        $drawn=[regex]::Matches($log,"BEAM_DRAW rail=$kind length=[\d.]+ valid=1").Count
        if($drawn -ne $expectedBeams){throw "Expected $expectedBeams $type paths, drew $drawn on $peer"}
    }
    # Eight dual-layer Chorus links plus two stationary Needle ribbons in Circuit.
    # Arena beams instead leave a 3 cm mark only at a resolved impact.
    $expectedSpans=if($currentCircuit){18}else{0}
    if(!$Circuit){
        $contacts=@($events|Where-Object {
            $_.Groups[1].Value -in 'channel','focus' -and $_.Groups[6].Value -eq '1'
        }).Count
        $shortMarks=[regex]::Matches($log,'PULSE_DRAW span=1 length=3\.00 path=3\.00 valid=1').Count
        if($shortMarks -ne $contacts){throw "Expected $contacts short beam contacts, drew $shortMarks on $peer"}
        $expectedSpans=$contacts
    }
    if($spans -ne $expectedSpans){throw "Wrong trace count or style on $peer ($spans/$expectedSpans)"}
    [ordered]@{peer=$peer;paths=$events.Count;maxCoordinateErrorCm=[math]::Round($worst,4);glints=$moving.Count;spans=$spans;pool=$maxPool}
}
$results | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$Directory\delivery.json"
"PASS $($sends.Count) paths on both clients including origin, contact position, action identity, short traces and cleanup."
