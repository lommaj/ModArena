# Compare first receipt of each replicated burst with authority, in server seconds.
param([Parameter(Mandatory)][string[]]$Logs,[switch]$Delayed,[switch]$Molotov)
$ErrorActionPreference='Stop'
if($Logs.Count -ne 3){throw 'Expected server and two client logs'}
$paths=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$peers=[Collections.Generic.HashSet[int]]::new()
$receipts=foreach($n in 0..2){
    $file=Get-Item -LiteralPath $Logs[$n]
    if($file -isnot [IO.FileInfo] -or !$paths.Add($file.FullName)){throw 'Expected three distinct log files'}
    $entry=Get-Content -Raw -LiteralPath $file.FullName
    $done=[regex]::Matches($entry,'SESSION (server|client) complete\b')
    if($done.Count -ne 1 -or $done[0].Groups[1].Value -cne @('server','client','client')[$n]){
        throw "Wrong session role or completion count in $file"
    }
    if($n){
        $id=[regex]::Match($entry,'SESSION client complete id=(\d+)\b')
        if(!$id.Success -or !$peers.Add([int]$id.Groups[1].Value) -or $entry -match 'SALT (throw kind|inventory lane|fire buy lane|contacts kind)='){
            throw "Expected a unique client without server-side events in $file"
        }
    }
    $entry
}
$launch='SALT throw kind=(\d) time=([\d.]+)'
$burst='SALT burst kind=(\d) time=([\d.]+) age=(-?[\d.]+) point=(-?[\d.]+),(-?[\d.]+),(-?[\d.]+)'
$server=$receipts[0]
$starts=[regex]::Matches($server,$launch)
$ends=[regex]::Matches($server,$burst)
$inventory=[regex]::Matches($server,'SALT inventory lane=(\d) player=(\d+) before=(\d) after=(\d)')
$contacts=[regex]::Matches($server,'SALT contacts kind=(\d) bounces=(\d+)')
$visibility=[regex]::Matches($server,'SALT visibility kind=(\d) blocked=(\d) range=([\d.]+)')
$maxError=0.;$maxDistance=0.;$maxAge=0.
$limit=if($Delayed){.30}else{.15}
$smokeIndices=4,5,10,11,16,17
if($Molotov){
    # Two fresh pistol rounds, swapping thrower and target. Fire ends at
    # the smoke burst, well before its natural seven second timeout.
    $smokeIndices=1,3
    $buys=[regex]::Matches($server,'SALT fire buy lane=(\d) player=(\d+) credits=100 mask=10 cycle=1,3\b')
    $uses=[regex]::Matches($server,'SALT fire lane=(\d) player=(\d+) kind=(\d) mask=(\d) hp=(\d+)')
    $checks=[regex]::Matches($server,'SALT fire lane=(\d) step=(\d) remaining=(\d) hp=(\d+)')
    if($starts.Count -ne 4 -or $ends.Count -ne 4 -or $contacts.Count -ne 4 -or
       $buys.Count -ne 2 -or $uses.Count -ne 4 -or $checks.Count -ne 6 -or
       $buys[0].Groups[2].Value -eq $buys[1].Groups[2].Value){throw 'Expected opposite fire/smoke pairs'}
    $owners=@($buys[0].Groups[2].Value,$buys[1].Groups[2].Value)
    foreach($lane in 0,1){
        $i=2*$lane
        $owner=$buys[$lane].Groups[2].Value
        if([int]$buys[$lane].Groups[1].Value -ne $lane -or $buys[$lane].Index -ge $starts[$i].Index){
            throw "Missing fire purchase in lane $lane"
        }
        foreach($k in 0,1){
            $n=$i+$k
            $kind=@(3,1)[$k]
            $g=$uses[$n].Groups
            if([int]$g[1].Value -ne $lane -or $g[2].Value -ne $owner -or [int]$g[3].Value -ne $kind -or
               [int]$g[4].Value -ne @(2,0)[$k] -or [int]$starts[$n].Groups[1].Value -ne $kind -or
               [int]$ends[$n].Groups[1].Value -ne $kind -or [int]$contacts[$n].Groups[1].Value -ne $kind -or
               $starts[$n].Index -ge $uses[$n].Index -or $uses[$n].Index -ge $ends[$n].Index){
                throw "Wrong owner, inventory or payload on fire pair $n"
            }
            $dt=[double]$ends[$n].Groups[2].Value-[double]$starts[$n].Groups[2].Value
            if(!$k){
                if($dt -le 0 -or $dt -gt .35 -or [int]$contacts[$n].Groups[2].Value -ne 0 -or [int]$g[5].Value -ne 100){
                    throw "Expected immediate floor break, lane $lane"
                }
            }else{
                $damage=100-[int]$g[5].Value
                if($damage -le 0 -or $damage%12 -ne 0 -or [math]::Abs($dt-1.45) -gt .05){
                    throw "Wrong fire ticks or smoke fuse, lane $lane"
                }
                $maxError=[math]::Max($maxError,[math]::Abs($dt-1.45))
            }
        }
        $remainingHP=[int]$checks[3*$lane].Groups[4].Value
        if($remainingHP -le 0 -or $remainingHP -ge 100-$damage -or (100-$remainingHP)%12 -ne 0){
            throw "No sustained burn before smoke, lane $lane"
        }
        foreach($k in 0..2){
            $g=$checks[3*$lane+$k].Groups
            if([int]$g[1].Value -ne $lane -or [int]$g[2].Value -ne 3+$k -or
               [int]$g[3].Value -ne @(1,1,0)[$k] -or [int]$g[4].Value -ne $remainingHP){
                throw "Fire damage or cleanup after extinguishing, lane $lane"
            }
        }
    }
}else{
    if($starts.Count -ne 18 -or $ends.Count -ne 18 -or $inventory.Count -ne 18 -or $contacts.Count -ne 18){
        throw "Expected 18 launches, inventory checks, contacts and bursts. Saw $($starts.Count), $($inventory.Count), $($contacts.Count), $($ends.Count)"
    }
    $owners=@($inventory[0].Groups[2].Value,$inventory[1].Groups[2].Value)
    if($owners[0] -eq $owners[1]){throw 'Two different throwers are required'}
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
}
if(!$peers.SetEquals([int[]]$owners)){throw 'Client identities do not match both authoritative throwers'}
foreach($index in 0..2){
    $path=$Logs[$index]
    $content=$receipts[$index]
    if($Delayed){
        foreach($setting in 'PktLag set to 60','PktLagVariance set to 15','PktLoss set to 2'){
            if($content -notmatch "LogNet: $setting\b"){throw "Missing simulated network setting '$setting' in $path"}
        }
    }
    $haze=[regex]::Matches($content,'SALT haze time=([\d.]+) obscures=1')
    $clear=[regex]::Matches($content,'SALT smoke clear time=([\d.]+) age=([\d.]+)')
    if($Molotov){
        $retired=[regex]::Matches($content,'SALT fire clear time=([\d.]+) age=([\d.]+) destroyed=1\b')
        if($retired.Count -ne 2){throw "Expected two extinguished fires in $path"}
        foreach($k in 0,1){
            $ignition=$ends[2*$k].Groups[2].Value
            $smoke=[double]$ends[2*$k+1].Groups[2].Value
            $age=[double]$retired[$k].Groups[2].Value
            $skew=if($path -eq $Logs[0]){.001}else{$limit}
            if($retired[$k].Groups[1].Value -ne $ignition -or $age -lt 1.5 -or $age -gt 3.0 -or
               [math]::Abs([double]$ignition+$age-$smoke) -gt $skew){throw "Fire not extinguished by smoke in $path, lane $k"}
        }
    }
    if($haze.Count -ne $smokeIndices.Count -or $clear.Count -ne $smokeIndices.Count){throw "Smoke visibility or cleanup failed for $path"}
    for($k=0;$k -lt $smokeIndices.Count;$k++){
        $time=$ends[$smokeIndices[$k]].Groups[2].Value
        if($time -ne $haze[$k].Groups[1].Value -or $time -ne $clear[$k].Groups[1].Value -or
           [Math]::Abs([double]$clear[$k].Groups[2].Value-6.) -gt $limit){throw "Smoke lifetime mismatch $k in $path"}
    }
}
foreach($index in 1,2){
    $path=$Logs[$index]
    $seen=[regex]::Matches($receipts[$index],$burst)
    if($seen.Count -ne $ends.Count){throw "Expected $($ends.Count) bursts in $path, saw $($seen.Count)"}
    for($n=0;$n -lt $ends.Count;$n++){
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
$summary=if($Molotov){'2 Molotov floor breaks with periodic damage, smoke extinguish and cleanup on both clients'}else{'18 alternating throws across open, bouncing and covered lanes, including six smoke clouds on both clients'}
"PASS $summary. Maximum fuse error {0:F1} ms, estimated arrival offset {1:F1} ms, position difference {2:F2} cm" -f ($maxError*1000),($maxAge*1000),$maxDistance
