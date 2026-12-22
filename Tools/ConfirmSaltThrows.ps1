# Compare first receipt of each replicated burst with authority, in server seconds.
param([Parameter(Mandatory)][string[]]$Logs,[switch]$Delayed)
$ErrorActionPreference='Stop'
if($Logs.Count -ne 3){throw 'Expected server and two client logs'}
$launch='SALT throw kind=(\d) time=([\d.]+)'
$burst='SALT burst kind=(\d) time=([\d.]+) age=(-?[\d.]+) point=(-?[\d.]+),(-?[\d.]+),(-?[\d.]+)'
$server=Get-Content -Raw -LiteralPath $Logs[0]
$starts=[regex]::Matches($server,$launch)
$ends=[regex]::Matches($server,$burst)
$inventory=[regex]::Matches($server,'SALT inventory lane=(\d) player=(\d+) before=(\d) after=(\d)')
$contacts=[regex]::Matches($server,'SALT contacts kind=(\d) bounces=(\d+)')
$visibility=[regex]::Matches($server,'SALT visibility kind=(\d) blocked=(\d) range=([\d.]+)')
if($starts.Count -ne 18 -or $ends.Count -ne 18 -or $inventory.Count -ne 18 -or $contacts.Count -ne 18){
    throw "Expected 18 launches, inventory checks, contacts and bursts. Saw $($starts.Count), $($inventory.Count), $($contacts.Count), $($ends.Count)"
}
$owners=@($inventory[0].Groups[2].Value,$inventory[1].Groups[2].Value)
if($owners[0] -eq $owners[1]){throw 'Two different throwers are required'}
$maxError=0.;$maxDistance=0.;$maxAge=0.
$limit=if($Delayed){.30}else{.15}
foreach($n in 0..17){
    $lane=[Math]::Floor($n/6)
    $expected=@(0,0,2,2,1,1)[$n%6]
    $mask=@(7,7,6,6,2,2)[$n%6]
    $info=$inventory[$n].Groups
    if([int]$info[1].Value -ne $lane -or $info[2].Value -ne $owners[$n%2] -or
       [int]$info[3].Value -ne $mask -or [int]$info[4].Value -ne ($mask -bxor (1 -shl $expected))){
        throw "Wrong thrower or consumption on throw $n"
    }
    $bounce=[int]$contacts[$n].Groups[2].Value
    if([int]$contacts[$n].Groups[1].Value -ne $expected -or $bounce -gt 6 -or ($lane -eq 1 -and !$bounce)){
        throw "Bad contact count or kind on throw $n"
    }
    $start=$starts[$n].Groups
    $end=$ends[$n].Groups
    if([int]$start[1].Value -ne $expected -or [int]$end[1].Value -ne $expected){throw "Wrong payload on throw $n"}
    $fuse=if($expected -eq 2){1.15}else{1.45}
    $errorSeconds=[Math]::Abs([double]$end[2].Value-[double]$start[2].Value-$fuse)
    if($errorSeconds -gt .05){throw "Throw $n missed fuse by $errorSeconds s"}
    $maxError=[Math]::Max($maxError,$errorSeconds)
}
if($visibility.Count -ne 12){throw "Expected 12 HE/flash visibility checks, saw $($visibility.Count)"}
foreach($n in 0..11){
    $v=$visibility[$n].Groups
    if([int]$v[1].Value -ne @(0,0,2,2)[$n%4] -or [int]$v[2].Value -ne [int]($n -ge 8)){
        throw "Unexpected sight line on HE/flash sample $n"
    }
}
foreach($path in $Logs){
    $content=Get-Content -Raw -LiteralPath $path
    if($Delayed){
        foreach($setting in 'PktLag set to 60','PktLagVariance set to 15','PktLoss set to 2'){
            if($content -notmatch "LogNet: $setting\b"){throw "Missing simulated network setting '$setting' in $path"}
        }
    }
    $haze=[regex]::Matches($content,'SALT haze time=([\d.]+) obscures=1')
    $clear=[regex]::Matches($content,'SALT smoke clear time=([\d.]+) age=([\d.]+)')
    if($haze.Count -ne 6 -or $clear.Count -ne 6){throw "Smoke visibility or cleanup failed for $path"}
    foreach($k in 0..5){
        $time=$ends[@(4,5,10,11,16,17)[$k]].Groups[2].Value
        if($time -ne $haze[$k].Groups[1].Value -or $time -ne $clear[$k].Groups[1].Value -or
           [Math]::Abs([double]$clear[$k].Groups[2].Value-6.) -gt $limit){throw "Smoke lifetime mismatch $k in $path"}
    }
}
foreach($path in $Logs[1..2]){
    $seen=[regex]::Matches((Get-Content -Raw -LiteralPath $path),$burst)
    if($seen.Count -ne 18){throw "Expected 18 bursts in $path, saw $($seen.Count)"}
    foreach($n in 0..17){
        $sample=$seen[$n].Groups
        $end=$ends[$n].Groups
        if($sample[1].Value -ne $end[1].Value -or $sample[2].Value -ne $end[2].Value){throw "Burst identity or timestamp mismatch $n in $path"}
        $age=[Math]::Abs([double]$sample[3].Value)
        $d2=0.
        foreach($axis in 4..6){$d2+=[Math]::Pow([double]$sample[$axis].Value-[double]$end[$axis].Value,2)}
        $maxDistance=[Math]::Max($maxDistance,[Math]::Sqrt($d2))
        $maxAge=[Math]::Max($maxAge,$age)
        if($age -gt $limit -or $d2 -gt 4.){throw "Burst $n in $path differs by $age s and $([Math]::Sqrt($d2)) cm"}
    }
}
'PASS 18 alternating throws across open, bouncing and covered lanes, including six smoke clouds on both clients. Maximum fuse error {0:F1} ms, estimated arrival offset {1:F1} ms, position difference {2:F2} cm' -f ($maxError*1000),($maxAge*1000),$maxDistance
