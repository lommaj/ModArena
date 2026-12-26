#requires -Version 7.4
# Two cooked Development clients and a dedicated server built from the same snapshot.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [ValidateSet('All','Reload','Throw','Delay')][string]$Case='All',
    [ValidateRange(1024,65532)][int]$Port=18620,
    [switch]$Salt720p120,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
$job=(Resolve-Path -LiteralPath $PackageRoot).Path
if((Get-Content -Raw -LiteralPath "$job\configuration.txt").Trim() -ne 'Development'){
    throw 'Use a Development job from PackageWindows.ps1 for the scripted multiplayer tests.'
}
$win="$job\Archive\Windows"
$game="$win\ModArena"
$exe="$game\Binaries\Win64\ModArena.exe"
$project="$job\Project\ModArena.uproject"
$server="$job\Project\Binaries\Win64\UnrealEditor-ModArena.dll"
$hashes=Get-Content -LiteralPath "$job\archive-sha256.txt"
foreach($file in @((Get-Item -LiteralPath $exe)) + @(Get-ChildItem -LiteralPath "$game\Content\Paks" -File)){
    $path=[IO.Path]::GetRelativePath($job,$file.FullName)
    if("$((Get-FileHash -LiteralPath $file.FullName).Hash) $path" -notin $hashes){throw "Package mismatch $path"}
}
$assets=Get-Content -LiteralPath "$win\Manifest_UFSFiles_Win64.txt"
foreach($name in 'Wave','Skip158','Chime158','Reach158','SaltPrism','Spark','Veil158','M4A1S158','Deagle158'){
    foreach($part in 'Mag','Open'){
        $asset="ModArena/Content/Pickups/Armory/Reloads/SM_$($name)_$part.uasset"
        if(!($assets -match ('^'+[regex]::Escape($asset)+'(\s|$)'))){throw "Missing cooked mesh $asset"}
    }
}
$inputs=Get-Content -LiteralPath "$job\arena-snapshot.txt"
foreach($file in Get-ChildItem -LiteralPath "$job\Project\Source" -Recurse -File){
    $path=[IO.Path]::GetRelativePath($job,$file.FullName)
    if("$((Get-FileHash -LiteralPath $file.FullName).Hash) $path" -notin $inputs){throw "Source mismatch $path"}
}
Write-Output "Package $job"
Write-Output "Client $((Get-FileHash -LiteralPath $exe).Hash)"
Write-Output "Server module $((Get-FileHash -LiteralPath $server).Hash)"
$pair=@{Mode='SALTRUN';Arena='Saltworks';ClientBinary=$exe;SaltServerProject=$project;RenderSalt=$true;EngineRoot=$EngineRoot}
function Confirm-StrikeReloads([string]$HostText,[string[]]$Peers) {
    # Independent of the compiled catalog, including the melee-only kit.
    $specs=@(
        'spark damage=28 critical=60 cadence=150 cost=0 range=8000 depth=0 single=1 ammo=12/36 reload=1600'
        'wave damage=36 critical=108 cadence=110 cost=2 range=8000 depth=165 single=0 ammo=30/90 reload=2350'
        'saltprism damage=115 critical=115 cadence=1150 cost=4 range=8000 depth=225 single=0 ammo=5/20 reload=3000'
        'skip damage=22 critical=48 cadence=85 cost=1 range=2400 depth=0 single=0 ammo=30/90 reload=2000'
        'reach damage=53 critical=95 cadence=260 cost=3 range=9600 depth=190 single=1 ammo=20/60 reload=2400'
        'fold damage=18 critical=0 cadence=580 cost=3 range=1850 depth=0 single=0 ammo=8/32 reload=580'
        'chime damage=32 critical=0 cadence=185 cost=3 range=3200 depth=165 single=0 ammo=24/72 reload=2100'
        'knot damage=55 critical=110 cadence=240 cost=1 range=195 depth=0 single=0 ammo=0/0 reload=0'
        'veil damage=34 critical=85 cadence=165 cost=2 range=3500 depth=0 single=1 ammo=12/36 reload=1800'
        'm4a1s damage=33 critical=98 cadence=95 cost=2 range=8000 depth=165 single=0 ammo=25/75 reload=2150'
        'deagle damage=53 critical=140 cadence=260 cost=1 range=6200 depth=160 single=1 ammo=7/35 reload=2200'
    )
    $kits=[regex]::Matches($HostText,'SESSION kit \d+ [^\r\n]+')
    if($kits.Count -ne $specs.Count){throw 'Missing eleven-kit specifications'}
    foreach($i in 0..10){
        if($kits[$i].Value.TrimEnd() -cne "SESSION kit $i $($specs[$i])"){throw "Kit $i mismatch $($kits[$i].Value)"}
        if($i -eq 7){continue}
        $counts=[regex]::Match($specs[$i],'ammo=(\d+)/(\d+)')
        $loaded=[int]$counts.Groups[1].Value
        $reserve=[int]$counts.Groups[2].Value
        foreach($start in 'partial','empty'){
            $used=if($start -eq 'partial'){1}else{$loaded}
            $ammo="$loaded/$($reserve-$used)"
            $key="SESSION matrix kit=$i"
            $authority=[regex]::Escape("$key start=$start verified ammo=$ammo")
            if([regex]::Matches($HostText,"(?m)$authority\s*$").Count -ne 1){throw "Expected one authority result $i $start"}
            foreach($peer in $Peers){
                foreach($view in 'owner','remote'){
                    $moving=[int]($view -eq 'owner' -and $start -eq 'partial')
                    $row="$key view=$view start=$start cycle=complete ammo=$ammo moving=$moving"
                    if([regex]::Matches($peer,'(?m)'+[regex]::Escape($row)+'\s*$').Count -ne 1){throw "Expected one $row"}
                }
            }
        }
    }
    if(!$HostText.Contains('SESSION reload interrupted drop=29/90 death=cancelled respawn=12/36')){
        throw 'Drop, death or reset evidence missing'
    }
    if(!$HostText.Contains('SESSION blade verified both clients')){throw 'Missing server blade confirmation'}
    $roles=foreach($peer in $Peers){
        if(!$peer.Contains('SESSION blade owner=extended remote=extended recovered=2 flash=0 ammo=0/0')){
            throw 'Missing owner or remote knife thrust and recovery'
        }
        $events=[regex]::Matches($peer,'SESSION follow reload view=(owner|spectator) (detached|seated ammo=30/89)')
        if($events.Count -ne 2 -or $events[0].Groups[1].Value -ne $events[1].Groups[1].Value -or
           $events[0].Groups[2].Value -ne 'detached' -or $events[1].Groups[2].Value -ne 'seated ammo=30/89'){
            throw 'Invalid follow-camera reload sequence'
        }
        $events[0].Groups[1].Value
    }
    if(($roles | Sort-Object) -join ',' -ne 'owner,spectator'){throw 'Expected owner and teammate follow camera'}
    'PASS eleven kit specs, 20 reloads per view per client, moving partial reloads, spectator, drop, death and reset.'
}

function Confirm-StrikeOutcomes([string]$HostText,[string[]]$Peers){
    $rows=[regex]::Matches($HostText,'SALT outcome kind=(\d) blocked=(\d) range=([\d.]+) facing=(-?[\d.]+) damage=(-?\d+) blind=([\d.]+)')
    if($rows.Count -ne 12){throw "Expected 12 HE and flash outcomes, saw $($rows.Count)"}
    $flashes=@()
    foreach($n in 0..11){
        $g=$rows[$n].Groups
        $range=[double]$g[3].Value
        $facing=[double]$g[4].Value
        $blocked=$n -ge 8
        $flash=$n%4 -ge 2
        $damage=0
        $strength=0.
        if(!$blocked -and !$flash){$damage=[math]::Floor(95*[math]::Max(0.,1.-$range/425.)+.5)}
        if(!$blocked -and $flash){
            $strength=[math]::Max(0.,1.-$range/1150.)*[math]::Clamp(.5+.55*$facing,.08,1.)
            if($strength -lt .06){$strength=0.}else{$flashes+=$strength}
        }
        if([int]$g[1].Value -ne 2*[int]$flash -or [int]$g[2].Value -ne [int]$blocked -or
           [int]$g[5].Value -ne $damage -or [math]::Abs([double]$g[6].Value-$strength*1.1) -gt .00001){
            throw "Incorrect damage or flash duration for sample $n $($rows[$n].Value)"
        }
    }
    $received=@([regex]::Matches(($Peers -join "`n"),'SALT flash received strength=([\d.]+)') |
        ForEach-Object {[double]$_.Groups[1].Value} | Sort-Object)
    $sent=@($flashes | Sort-Object)
    if(!$sent.Count -or $received.Count -ne $sent.Count){throw 'Missing or duplicate flash receipt'}
    foreach($n in 0..($sent.Count-1)){
        if([math]::Abs($sent[$n]-$received[$n]) -gt .00001){throw 'Flash strength differs on client'}
    }
    "PASS exact HE damage, covered targets, server blindness and $($sent.Count) client flash strengths."
}

foreach($run in 'Reload','Throw','Delay'){
    if($Case -notin 'All',$run){continue}
    $options=@{SaltReloads=$run -eq 'Reload';SaltThrows=$run -ne 'Reload';ThrowDelay=$run -eq 'Delay';Salt720p120=$Salt720p120}
    $offset=@{Reload=0;Throw=1;Delay=2}[$run]
    $folder=$null
    & "$PSScriptRoot\TestLocalSession.ps1" @pair @options -Port ($Port+$offset) | ForEach-Object {
        if($_ -match '^Salt delivery (.+)$'){$folder=$Matches[1]}
        $_
    }
    if(!$folder){throw "No evidence folder reported for $run"}
    $hostText=Get-Content -Raw -LiteralPath "$folder\Game-server.log"
    $peers=foreach($n in 1..2){Get-Content -Raw -LiteralPath "$folder\Game-client$n.log"}
    if($run -eq 'Reload'){Confirm-StrikeReloads $hostText $peers}
    else{Confirm-StrikeOutcomes $hostText $peers}
}
