#requires -Version 7.4
# Fixtures run by default. Matches lets idle-user DM/TDM games run normally.
[CmdletBinding()]
param(
    [ValidateSet('Fixtures','Matches','Fortress','All')][string]$Suite='Fixtures',
    [ValidateSet('Foundry','PumpHouse','Spillway')][string[]]$Maps=@('Foundry','PumpHouse','Spillway'),
    [ValidateSet('DM','TDM')][string[]]$Modes=@('DM','TDM'),
    [ValidateSet('Normal','Hard')][string[]]$Difficulty=@('Normal'),
    [int[]]$Seeds=@(7919),
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+$')][string]$ReviewRun,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,600)][int]$WallSeconds=240
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
if($ReviewRun){
    if($Suite -eq 'All'){throw 'Review one suite at a time'}
    $parent=if($Suite -eq 'Fortress'){'Unassisted'}else{'BotSupplies'}
    $source=(Resolve-Path -LiteralPath "$root\Saved\$parent\$ReviewRun").Path
    $prior=@(Get-Content -LiteralPath "$source\Results.json" -Raw|ConvertFrom-Json)
    $builds=@($prior.sha256|Select-Object -Unique)
    if($builds.Count -ne 1 -or $builds[0] -notmatch '^[a-fA-F0-9]{64}$'){throw 'Expected one recorded editor hash'}
    $sha=$builds[0]
}else{$sha=(Get-FileHash -LiteralPath $module).Hash}
$folder=(New-Item -ItemType Directory -Path "$root\Saved\BotSupplies\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Bot supply evidence $folder"
Write-Output "Module SHA-256 $sha"
$charges=@(0,12,52,0,8,10,80,7,2)
$delays=@(150,680,95,330,710,790,80,995,1250)
$results=[System.Collections.Generic.List[object]]::new()
# Shared actor/life checks for regular matches, supply fixtures and both
# rounds of a fortress journey. A new round always gets a fresh ledger.
function Read-SupplyLedger($events,$row,[string]$session,[string]$output){
    $bags=@{}; $readyAt=@{}; $refill=@{}; $lives=@{}; $falling=@{}; $active=@{}
    $ledger=[Collections.Generic.List[object]]::new()
    $lastMs=0; $seq=0; $sides=@{}; $scores=@{}
    foreach($e in $events){
        ++$seq
        if($e.session -cne $session -or $e.map -ne $row.map -or $e.seq -ne $seq -or $e.ms -lt $lastMs){
            throw "Unexpected session, map, sequence or time at event $seq"
        }
        $lastMs=$e.ms
        $id=[string]$e.actor
        if($e.event -eq 'participant.join'){
            $sides[$id]=$e.value
            if($e.value -in 0,1){$scores[[string]$e.value]=0}
        }
        if($e.event -eq 'participant.fall'){
            if(!$active.ContainsKey($id) -or $e.value -ne $lives[$id] -or $falling.ContainsKey($id)){throw "Invalid fall for $id"}
            $falling[$id]=$e.value
        }
        if($e.event -in 'participant.spawn','participant.fall','score.deaths','participant.leave'){
            $bags.Remove($id)
            $readyAt.Remove($id)
            $active.Remove($id)
        }
        if($e.event -eq 'participant.spawn'){
            if($e.value -ne ([int]$lives[$id]+1)){throw "Bad life for $id at $seq"}
            $lives[$id]=$e.value
            if($row.mode -eq 'DM' -and !$scores.ContainsKey($id)){$scores[$id]=0}
            $falling.Remove($id)
            $active[$id]=[ordered]@{actor=$e.actor;life=$e.value;startMs=$e.ms;grants=@{};uses=@{};lastUse=$null}
            $ledger.Add($active[$id])
        }
        if($e.event -eq 'score.frags'){
            if($null -eq $row.firstFragMs){
                $row.firstFragMs=$e.ms
                $row.firstActor=$e.actor
                $row.lastSlotBeforeFirstFrag=$active[$id].lastUse
            }
            if($row.mode -eq 'DM'){$scores[$id]=$e.value}
        }
        if($e.event -eq 'score.team'){
            if($sides[$id] -notin 0,1){throw "Unknown team at event $seq"}
            $side=[string]$sides[$id]
            if($e.value -ne (1+[int]$scores[$side])){throw "Team score jumped at event $seq"}
            $scores[$side]=$e.value
        }
        if($row.mode -eq 'RELAY' -and $e.event -in 'pickup.gear','pickup.armor','gear.use'){
            throw "Relay granted base-game equipment at event $seq"
        }
        if($e.event -notin 'pickup.gear','gear.use'){continue}
        if(!$active.ContainsKey($id)){throw "No live player at event $seq"}
        $slot=[int]$e.value
        if($slot -lt 0 -or $slot -ge $charges.Count){throw "Invalid slot at event $seq"}
        if(!$bags.ContainsKey($id)){$bags[$id]=@{}}
        $bag=$bags[$id]
        $life=$active[$id]
        if($e.event -eq 'pickup.gear'){
            if(!$slot -or $e.ms+20 -lt $refill[$slot]){throw "Duplicate pickup at event $seq"}
            $refill[$slot]=$e.ms+$(if($slot -eq 8){35000}else{12000})
            $bag[$slot]=$charges[$slot]
            ++$life.grants[[string]$slot]
            if($e.actor -ge 10001){++$row.grants}
        }else{
            if($e.ms+12 -lt $readyAt[$id]){throw "Cooldown bypass at event $seq"}
            $readyAt[$id]=$e.ms+$delays[$slot]
            ++$life.uses[[string]$slot]
            $life.lastUse=$slot
            if(!$slot){continue}
            if(!$bag.ContainsKey($slot) -or ($charges[$slot] -gt 0 -and $bag[$slot] -le 0)){
                throw "No current-life charge at event $seq"
            }
            if($charges[$slot]){--$bag[$slot]}
            if($e.actor -ge 10001){++$row.upgraded; if($slot -eq 7){++$row.prism}}
        }
    }
    if($falling.Count){throw 'Fall without respawn'}
    $row.scores=$scores
    $row.lives=$ledger.Count
    $row.falls=@($events|Where-Object event -eq 'participant.fall').Count
    $ledger|ConvertTo-Json -Depth 5 -AsArray|Set-Content -LiteralPath $output
}
function Read-FortressRound($events,[string]$text,$row){
    $teams=@{}
    $carrier=@(-1,-1); $takenAt=@(0,0)
    $row.takes=0; $row.drops=0; $row.returns=0
    $row.detours=0; $row.unsticks=0
    $capture=$null
    foreach($e in $events){
        $id=[string]$e.actor
        if($e.event -eq 'participant.join'){$teams[$id]=$e.value}
        if($e.event -notin 'objective.take','objective.drop','objective.return','objective.capture'){continue}
        $flag=[int]$e.value
        if($flag -notin 0,1){throw "Invalid flag at event $($e.seq)"}
        switch($e.event){
            'objective.take' {
                if($teams[$id] -ne (1-$flag) -or $carrier[$flag] -ge 0){throw 'Invalid flag take'}
                $carrier[$flag]=$e.actor; $takenAt[$flag]=$e.ms; ++$row.takes
            }
            'objective.drop' {
                if($carrier[$flag] -ne $e.actor){throw 'Flag drop by a non-carrier'}
                $carrier[$flag]=-2; ++$row.drops
            }
            'objective.return' {
                # A forced return on fall is credited to the carrier. A timed
                # return can have no actor. A teammate may recover a drop.
                if($carrier[$flag] -eq -1 -or ($carrier[$flag] -ge 0 -and $carrier[$flag] -ne $e.actor) -or
                    ($carrier[$flag] -eq -2 -and $e.actor -ge 0 -and $teams[$id] -ne $flag)){throw 'Invalid flag return'}
                $carrier[$flag]=-1; ++$row.returns
            }
            'objective.capture' {
                if($capture -or $carrier[$flag] -ne $e.actor -or $carrier[1-$flag] -ne -1){throw 'Capture without possession or home flag'}
                $row.carryMs=$e.ms-$takenAt[$flag]
                $capture=$e
            }
        }
    }
    $wins=@($events|Where-Object event -eq 'round.win')
    $scores=@($events|Where-Object event -eq 'score.team')
    if(!$capture -or $row.carryMs -le 0 -or $wins.Count -ne 1 -or $scores.Count -ne 1 -or
        $capture.actor -lt 10001 -or $wins[0].actor -ne $capture.actor -or $scores[0].actor -ne $capture.actor -or
        $scores[0].seq -le $capture.seq -or $wins[0].seq -le $scores[0].seq -or $wins[0].value -ne 1){
        throw 'Expected one capture, team point and ordinary bot win'
    }
    $row.winner=$capture.actor; $row.winMs=$wins[0].ms
    $seen=@{}; $guards=@{}; $couriers=@{}; $recoveries=@{}
    foreach($m in [regex]::Matches($text,'TEAMROUTE id=(\d+) carrier=([01]) recover=([01]) guard=([01]) dropped=([01]) detour=(\d+) unsticks=(\d+)')){
        $g=$m.Groups
        $id=$g[1].Value
        if(!$teams.ContainsKey($id) -or [int]$id -lt 10001){throw "Unknown bot on route $id"}
        $seen[$id]=$true
        if($g[2].Value -eq '1'){$couriers[$id]=$true}
        if($g[4].Value -eq '1'){$guards[$id]=$true}
        if([int]$g[6].Value){
            if($row.mode -eq 'RELAY' -or $m.Value -notmatch 'carrier=0 recover=0 guard=0 dropped=0'){
                throw "Supplies overrode an objective or role. $($m.Value)"
            }
            ++$row.detours
        }
        $recoveries[$id]=[int]$g[7].Value
    }
    if($seen.Count -ne 3 -or !$guards.Count -or !$couriers.ContainsKey([string]$capture.actor)){
        throw 'Expected route observations from three bots, including a guard and the winning carrier'
    }
    $row.unsticks=($recoveries.Values|Measure-Object -Sum).Sum
    $row.continuingLife=0
    foreach($m in [regex]::Matches($text,'TEAMROUTE blocked id=(\d+) t=(\d+\.\d+)')){
        $actor=[int]$m.Groups[1].Value
        $ms=[Math]::Round(1000*[double]::Parse($m.Groups[2].Value,[Globalization.CultureInfo]::InvariantCulture))
        $lifetimes=@($events|Where-Object {$_.actor -eq $actor -and $_.event -in 'participant.spawn','participant.fall','score.deaths'})
        $before=$lifetimes | Where-Object {$_.ms -le $ms} | Select-Object -Last 1
        if(!$before -or $before.event -ne 'participant.spawn'){throw "No living runner at steering correction for $actor at $ms ms"}
        $next=$lifetimes | Where-Object {$_.ms -gt $ms} | Select-Object -First 1
        if(($next -and $next.event -eq 'participant.spawn') -or ($before.ms -ge $ms-20)){
            throw "Steering correction replaced a life for $actor at $ms ms"
        }
        ++$row.continuingLife
    }
}
function Read-FortressRun([string]$source){
    $history=@(Get-Content "$source\Results.json" -Raw|ConvertFrom-Json)
    foreach($mode in 'CTF','RELAY'){foreach($map in 'Sunlock','Cableworks'){
        $case="$mode-$map"
        $check=@($history|Where-Object {$_.map -eq $map -and $_.mode -eq $mode})
        if($check.Count -ne 1 -or !$check[0].replay -or $check[0].result -ne 'pass' -or $check[0].sha256 -ne $sha){
            throw "Missing passing replay for $case on this build"
        }
        $text=Get-Content -LiteralPath "$source\$case\Game.log" -Raw
        $parts=@([regex]::Split($text,'(?=FRONT stage=Match mode=)'))
        $files=@(Get-ChildItem -LiteralPath "$source\$case" -Recurse -File -Filter '*.jsonl')
        if($parts.Count -ne 3 -or $files.Count -ne 2){throw "Incomplete rematch evidence for $case"}
        foreach($round in 1,2){
            if($parts[$round] -notmatch 'STATS session=([A-Fa-f0-9]+)'){throw 'Missing session ID'}
            $session=$Matches[1]
            $stream=@($files|Where-Object BaseName -ceq $session)
            if($stream.Count -ne 1 -or $session -in $results.session){throw 'Missing or reused session'}
            $events=@(Get-Content -LiteralPath $stream[0].FullName|ConvertFrom-Json)
            $label="$case-$round"
            $row=[ordered]@{case=$label;map=$map;mode=$mode;round=$round;session=$session;grants=0;upgraded=0;prism=0;sha256=$sha;source=(Split-Path $source -Leaf)}
            Read-SupplyLedger $events $row $session "$folder\$label-Lives.json"
            Read-FortressRound $events $parts[$round] $row
            if($mode -eq 'CTF' -and !$row.upgraded){throw "$label had no bot use of shared upgrades"}
            $row.result='pass'
            $results.Add([pscustomobject]$row)
            Write-Output "PASS $label winMs=$($row.winMs) carryMs=$($row.carryMs) drops=$($row.drops) returns=$($row.returns) upgrades=$($row.upgraded) detours=$($row.detours) unsticks=$($row.unsticks)"
        }
    }}
    $results|ConvertTo-Json -Depth 5 -AsArray|Set-Content -LiteralPath "$folder\Results.json"
}
function Invoke-SupplyCheck([string]$Map,[string]$Mode,[string]$Kind,[string]$Level='Normal',[int]$Seed=7919){
    $label="$Kind-$Map-$Mode-$Level-$Seed"
    $dir=if($ReviewRun){"$source\$label"}else{(New-Item -ItemType Directory -Path "$folder\$label").FullName}
    $log="$dir\Game.log"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($Map)?Mode=$($Mode)?Difficulty=$($Level)?Front=Match?Target=10?TimeLimit=600"
    $opts=@("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding',
        '-MULTIHOME=127.0.0.1','-nosound','-NoSplash','-unattended','-nop4','-UseFixedTimeStep','-FPS=60',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        "-BotSeed=$Seed","-UserDir=$dir","-AbsLog=$log")
    if($Kind -eq 'Units'){
        $opts+=@('-ExecCmds=Automation RunTests ModArena.AI.SupplyRoutes+ModArena.AI.TeamTiming','-TestExit=Automation Test Queue Empty')
    }elseif($Kind -eq 'Fixture'){$opts+=@('-BotSupplyProof','-ArenaStats')}
    else{$opts+=@('-ArenaStats','-SECONDS=300')}
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($opt in $opts){$start.ArgumentList.Add($opt)}
    $row=[ordered]@{case=$label;result='fail';map=$Map;mode=$Mode;difficulty=$Level;seed=$Seed;
        grants=0;upgraded=0;prism=0;firstFragMs=$null;winMs=$null;winner=$null;problem='';sha256=$sha}
    try{
        if(!$ReviewRun){
            if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during tests'}
            $proc=[Diagnostics.Process]::Start($start)
            try{
                $proc.BeginOutputReadLine()
                if(!$proc.WaitForExit($WallSeconds*1000)){$proc.Kill($true);throw 'Wall timeout'}
                if($proc.ExitCode){throw "Exit $($proc.ExitCode)"}
            }finally{$proc.Dispose()}
        }
        $text=Get-Content -LiteralPath $log -Raw
        if($text -match 'BOTSUPPLY failed [^\r\n]+'){throw $Matches[0]}
        if($text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|Result=\{Fail'){throw 'Runtime error'}
        if($Kind -eq 'Units'){
            if($text -notmatch 'Result=\{Success\}.*SupplyRoutes'){throw 'Missing SupplyRoutes automation'}
            if($text -notmatch 'Result=\{Success\}.*TeamTiming'){throw 'Missing TeamTiming automation'}
        }else{
            $files=@(Get-ChildItem -LiteralPath $dir -File -Recurse -Filter '*.jsonl')
            if($files.Count -ne 1){throw "Expected one stats stream, got $($files.Count)"}
            $events=@(Get-Content -LiteralPath $files[0].FullName|ForEach-Object {ConvertFrom-Json -InputObject $_})
            if(!$text.Contains("STATS finished events=$($events.Count) dropped=0") -or
               $events[0].event -ne 'round.open' -or $events[-1].event -ne 'round.close'){throw 'Incomplete event stream'}
            $row.session=$files[0].BaseName
            Read-SupplyLedger $events $row $row.session "$folder\$label-Lives.json"
            if($Kind -eq 'Fixture'){
                if(!$text.Contains("BOTSUPPLY passed mode=$Mode map=$Map ")){throw 'Missing fixture completion'}
                $grants=@($events|Where-Object event -eq 'pickup.gear')
                $damage=@($events|Where-Object event -eq 'impact.damage')
                if($Mode -eq 'INSTAGIB'){
                    if($row.falls -ne 2 -or !$text.Contains('fixed kit protected guide and runner fall') -or
                       'score.deaths' -in $events.event -or 'score.frags' -in $events.event){throw 'Missing protected fixed-kit respawns'}
                    if($grants.Count -or 'gear.use' -in $events.event){throw 'Unexpected fixed-kit equipment'}
                }elseif($Mode -eq 'TDM'){
                    if(!$text.Contains('runner grace direct delayed field reset death') -or
                       $damage.Count -ne 2 -or $damage[0].value -ne 16 -or $damage[0].actor -ge 10001 -or
                       $damage[1].value -ne 100 -or $damage[1].actor -ne 10001){
                        throw 'Expected only post-grace direct contact and a single runner reset'
                    }
                }elseif(@($events|Where-Object {$_.event -eq 'participant.spawn' -and $_.actor -eq [int]::MaxValue}).Count -ne 3 -or
                    !$text.Contains("contested exhaustion respawn fall guide grace death runner effect retired")){throw 'Expected one elimination reset and one fall reset'}
                elseif($row.falls -ne 2 -or
                       'score.deaths' -in $events.event -or 'score.frags' -in $events.event){throw 'Expected one runner fall, one guide fall and no score'}
                elseif($damage.Count -ne 1 -or $damage[0].value -ne 14 -or $damage[0].actor -ge 10001){
                    throw 'Expected one post-grace guide contact'
                }
                elseif($grants.Count -ne 2 -or $grants[0].value -ne 1 -or $grants[0].actor -ge 10001 -or
                         $grants[1].value -ne 8 -or $grants[1].actor -ne [int]::MaxValue){throw 'Unexpected contest outcome'}
            }else{
                $wins=@($events|Where-Object event -eq 'round.win')
                if($wins.Count -ne 1 -or $wins[0].value -ne 10){throw 'Missing ten-point victory'}
                $row.winMs=$wins[0].ms; $row.winner=$wins[0].actor
                if(!$row.grants -or !$row.upgraded){throw 'No bot spent a collected upgrade'}
            }
        }
        $row.result='pass'
        Write-Output "PASS $label grants=$($row.grants) upgraded=$($row.upgraded) prism=$($row.prism) firstMs=$($row.firstFragMs) winMs=$($row.winMs)"
    }catch{
        $row.problem=$_.Exception.Message
        Write-Warning "$label $($row.problem). See $log"
    }
    $results.Add([pscustomobject]$row)
    $results|ConvertTo-Json -Depth 5 -AsArray|Set-Content -LiteralPath "$folder\Results.json"
}
if($Suite -in 'All','Fixtures'){
    Invoke-SupplyCheck 'Foundry' 'DM' 'Units'
    foreach($map in $Maps){Invoke-SupplyCheck $map 'DM' 'Fixture'}
    Invoke-SupplyCheck 'Foundry' 'TDM' 'Fixture'
    Invoke-SupplyCheck 'PumpHouse' 'INSTAGIB' 'Fixture'
}
if($Suite -in 'All','Matches'){
    if($ReviewRun){
        $games=@($prior|Where-Object {$_.case -like 'Match-*'})
        if(!$games.Count){throw 'No recorded matches'}
        foreach($g in $games){
            if($g.mode -notin 'DM','TDM' -or $g.map -notin 'PumpHouse','Foundry','Spillway' -or $g.difficulty -notin 'Normal','Hard'){
                throw 'Invalid recorded match settings'
            }
            Invoke-SupplyCheck $g.map $g.mode 'Match' $g.difficulty ([int]$g.seed)
        }
    }else{
        foreach($map in $Maps){foreach($mode in $Modes){foreach($level in $Difficulty){foreach($seed in $Seeds){
            Invoke-SupplyCheck $map $mode 'Match' $level $seed
        }}}}
    }
    $team=@($results|Where-Object {$_.case -like 'Match-*' -and $_.mode -eq 'TDM' -and $_.result -eq 'pass'})
    if($team.Count){
        $opening=@($team|Where-Object lastSlotBeforeFirstFrag -eq 7).Count
        Write-Output "First scorer last used Prism in $opening of $($team.Count) team games. This does not establish cause."
        $baseline=@($team|Where-Object {$_.seed -eq 7919 -and $_.difficulty -eq 'Normal'})
        if(@($baseline.map|Select-Object -Unique).Count -eq 3){
            Write-Output "Normal 7919 upgrades across three arenas: $(($baseline.upgraded|Measure-Object -Sum).Sum), baseline 51."
        }
    }
}
if($Suite -in 'All','Fortress'){
    if($ReviewRun){
        & "$PSScriptRoot\TestUnassistedMatches.ps1" -ReviewRun $ReviewRun
    }else{
        & "$PSScriptRoot\TestUnassistedMatches.ps1" -Replay -Modes CTF,RELAY -EngineRoot $EngineRoot -WallSeconds $WallSeconds |
            ForEach-Object {
                if($_ -match '^Unassisted matches (.+)$'){$source=$Matches[1]}
                Write-Output $_
            }
    }
    Read-FortressRun $source
}
if('fail' -in $results.result){throw "Supply checks failed. See $folder"}
