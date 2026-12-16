#requires -Version 7.4
# Offline only. Reconcile the original ten-point TestBotSupplies match logs
# and event streams before comparing the same map and seed on Normal and Hard.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun,
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReferenceRun,
    [switch]$AsObject,
    [switch]$Partial,
    [switch]$SelfTest
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Join-Path (Split-Path $PSScriptRoot -Parent) "Saved\BotSupplies\$ReviewRun"

function Read-BotOpening($game,$events){
    $team=$game.mode -eq 'TDM'
    $runners='activeOnly' -in $game.PSObject.Properties.Name
    $activeOnly=$runners -and $game.activeOnly
    $players=@{}; $scores=@{}; $actors=@{}
    $prism=$null; $first=$null; $win=$null
    $human=@($events|Where-Object {$_.event -eq 'participant.join' -and $_.actor -lt 10001})
    if($human.Count -ne [int](!$activeOnly)){throw 'Unexpected local contestant count'}
    $local=if($activeOnly){'observer'}else{[string]$human[0].actor}
    $seq=0; $lastMs=0; $minDamageMs=[int]::MaxValue; $minReturnMs=[int]::MaxValue
    $points=0; $idleDeaths=0; $adjacentPrism=0; $upgraded=0; $prismUses=0
    $rosterSize=if($team -or $activeOnly){4}else{5}
    foreach($e in $events){
        $id=[string]$e.actor
        $prev=if($seq){$events[$seq-1]}
        if($e.seq -ne (++$seq) -or $e.ms -lt $lastMs -or $e.session -cne $game.session -or
           $e.map -cne $game.map -or $e.profile -cne 'FOUNDRY' -or $e.version -ne 1){
            throw "Invalid event sequence at $seq"
        }
        $lastMs=$e.ms
        # These short ordinary matches emit damage, death, frag and (in TDM)
        # a team point in order on the same tick. Never infer an attacker
        # from a neighbouring gear.use event, especially for delayed effects.
        if($prev -and $prev.event -eq 'score.deaths' -and $e.event -ne 'score.frags'){throw "Orphan death at $seq"}
        if($team -and $prev -and $prev.event -eq 'score.frags' -and $e.event -ne 'score.team'){throw "Missing team point at $seq"}
        if($e.event -eq 'participant.join'){
            if($players.ContainsKey($id) -or ($team -and $e.value -notin 0,1) -or
               ($runners -and ($e.actor -lt 0 -or $e.actor -gt 10004 -or (!$team -and $e.value -ne -1)))){
                throw "Invalid join at $seq"
            }
            $players[$id]=@{side=$(if($team){[string]$e.value}else{$id});life=0;health=0;deaths=0;frags=0}
        }
        # Snapshot DM opponents have a spawn event and no player-state join.
        if(!$team -and !$runners -and $e.event -eq 'participant.spawn' -and !$players.ContainsKey($id) -and $e.actor -ge 10001){
            $players[$id]=@{side=$id;life=0;health=0;deaths=0;frags=0}
        }
        $p=$players[$id]
        if($e.event -in 'participant.spawn','participant.fall','gear.use','pickup.gear','pickup.health','impact.damage','score.deaths',
            'score.frags','score.team','round.win' -and !$p){throw "Unknown contestant at $seq"}
        switch($e.event){
            'participant.leave' {throw "Unexpected departure in solo match at $seq"}
            'participant.fall' {
                if($p.health -le 0 -or $e.value -ne $p.life -or $seq -eq $events.Count -or
                   $events[$seq].event -ne 'participant.spawn' -or $events[$seq].actor -ne $e.actor){
                    throw "Invalid fall recovery at $seq"
                }
                $p.health=0
            }
            'participant.spawn' {
                if($p.health -or $e.value -ne 1+$p.life){throw "Invalid respawn at $seq"}
                $p.life=$e.value; $p.health=100; $p.start=$e.ms; $p.last=$null; $p.hasPrism=$false
                if(!$scores.ContainsKey($p.side)){$scores[$p.side]=0}
            }
            'pickup.health' {
                if($p.health -le 0 -or $e.value -ne [Math]::Min(35,100-$p.health)){throw "Invalid heal at $seq"}
                $p.health+=$e.value
            }
            'pickup.gear' {
                if($p.health -le 0 -or $e.value -notin 1..8){throw "Invalid pickup at $seq"}
                if($e.value -eq 7){
                    $p.hasPrism=$true
                    if(!$prism){$prism=$e}
                }
            }
            'gear.use' {
                if($id -eq $local -or $p.health -le 0 -or $e.value -notin 0..8){throw "Invalid action in idle fixture at $seq"}
                $actors[$id]=$true
                if($e.value -eq 7){
                    if(!$p.hasPrism){throw "Unowned Prism at $seq"}
                    ++$prismUses
                }
                if($e.value){++$upgraded}
                $p.last=$e
            }
            'impact.damage' {
                $age=$e.ms-$p.start
                # One fixed 60 Hz tick plus integer millisecond rounding.
                if($age -lt 982){throw "Damage during spawn protection at $seq"}
                if($e.value -le 0 -or $e.value -gt $p.health){throw "Invalid health debit at $seq"}
                $minDamageMs=[Math]::Min([int]$minDamageMs,[int]$age)
                if($p.life -gt 1){$minReturnMs=[Math]::Min([int]$minReturnMs,[int]$age)}
                $p.health-=$e.value
                if(!$p.health -and ($seq -eq $events.Count -or $events[$seq].event -ne 'score.deaths')){
                    throw "Missing death after lethal damage at $seq"
                }
            }
            'score.deaths' {
                if($prev.event -ne 'impact.damage' -or $prev.actor -ne $e.actor -or $prev.ms -ne $e.ms -or
                   $p.health -or $e.value -ne (++$p.deaths)){throw "Unmatched death at $seq"}
                if($id -eq $local){++$idleDeaths}
            }
            'score.frags' {
                $victim=$players[[string]$prev.actor]
                if($prev.event -ne 'score.deaths' -or $prev.ms -ne $e.ms -or $victim.side -eq $p.side -or
                   $e.value -ne (++$p.frags) -or $id -eq $local){throw "Unmatched frag at $seq"}
                if(!$team){$scores[$id]=$e.value}
                ++$points
                $near=$null -ne $p.last -and $p.last.seq -eq $seq-3 -and $p.last.ms -eq $e.ms
                if($near -and $p.last.value -eq 7){++$adjacentPrism}
                if(!$first){
                    $first=[pscustomobject]@{actor=$e.actor;side=$p.side;victim=$prev.actor;ms=$e.ms;adjacent=$near
                        slot=$(if($p.last){$p.last.value});useAgeMs=$(if($p.last){$e.ms-$p.last.ms})}
                }
            }
            'score.team' {
                if(!$team -or $prev.event -ne 'score.frags' -or $prev.actor -ne $e.actor -or
                   $prev.ms -ne $e.ms -or $e.value -ne (++$scores[$p.side])){throw "Unmatched team point at $seq"}
            }
            'round.win' {
                $kind=if($team){'score.team'}else{'score.frags'}
                if($win -or $prev.event -ne $kind -or $prev.actor -ne $e.actor -or $prev.ms -ne $e.ms -or
                   $e.value -ne 10 -or $scores[$p.side] -ne 10){throw "Invalid ten-point finish at $seq"}
                $win=$e
            }
        }
    }
    if(!$first -or !$win -or $events[0].event -ne 'round.open' -or $events[-1].event -ne 'round.close' -or
       $win.seq -ne $events.Count-1 -or $players.Count -ne $rosterSize -or
       $first.actor -ne $game.firstActor -or $first.ms -ne $game.firstFragMs -or $first.slot -ne $game.lastSlotBeforeFirstFrag -or
       $win.actor -ne $game.winner -or $win.ms -ne $game.winMs -or $prismUses -ne $game.prism -or $upgraded -ne $game.upgraded){
        throw 'Telemetry disagrees with opening, roster, item totals or result'
    }
    if($team -and @($players.Values|Where-Object side -eq '0').Count -ne 2){throw 'Unbalanced team roster'}
    if($activeOnly -and $actors.Count -ne 4){throw 'An active contestant never used an item'}
    if(@($game.scores.PSObject.Properties.Name).Count -ne $scores.Count){throw 'Incorrect number of scores'}
    $winner=$players[[string]$win.actor].side
    $runnerUp=0
    foreach($side in $scores.Keys){
        if($scores[$side] -ne $game.scores.$side){throw "Invalid final score for $side"}
        if($side -ne $winner){$runnerUp=[Math]::Max($runnerUp,[int]$scores[$side])}
    }
    if($runnerUp -ge 10){throw 'Two winners'}
    if($runners -and ($idleDeaths -ne $game.humanDeaths -or $points-$idleDeaths -ne $game.botDeaths -or
        !$game.botDeaths -or $minReturnMs -eq [int]::MaxValue)){throw 'Missing runner contest or fresh lives'}
    [pscustomobject]@{
        ActiveOnly=$activeOnly; WinnerSide=$winner; ScoringSides=@($scores.Values|Where-Object {$_ -gt 0}).Count
        Scores=$game.scores; WinnerActor=$win.actor; Lives=$game.lives; Grants=$game.grants
        Mode=$game.mode; Map=$game.map; Seed=$game.seed; Difficulty=$game.difficulty; Session=$game.session
        OpeningMs=$first.ms; WinnerMs=$win.ms; Points=$points; IdleDeaths=$idleDeaths; RunnerUp=$runnerUp
        FirstActor=$first.actor; FirstVictim=$first.victim; FirstVictimIdle=([string]$first.victim -eq $local)
        FirstActorSideWon=($first.side -eq $winner); FirstSlot=$first.slot; FirstUseAgeMs=$first.useAgeMs
        FirstPrismActor=$(if($prism){$prism.actor}); FirstPrismMs=$(if($prism){$prism.ms})
        PrismOwnerOpened=($null -ne $prism -and $prism.ms -le $first.ms -and $prism.actor -eq $first.actor)
        FirstPrismSideWon=$(if($prism){$players[[string]$prism.actor].side -eq $winner})
        AdjacentPrismOpener=($first.adjacent -and $first.slot -eq 7); AdjacentPrismPoints=$adjacentPrism
        EarliestDamageAgeMs=$minDamageMs; EarliestRespawnHitMs=$(if($minReturnMs -ne [int]::MaxValue){$minReturnMs})
        Upgraded=$upgraded; PrismUses=$prismUses
    }
}

function Test-OpeningRejections($game,$events){
    $hit=@($events|Where-Object event -eq impact.damage)[0]
    $kill=@($events|Where-Object event -eq score.frags)[0]
    $teamPoint=$events[$kill.seq]
    $winner=$events[-2]
    $joins=@($events|Where-Object event -eq 'participant.join')
    try{
        $joins[1].event='mod.active'
        $null=Read-BotOpening $game $events
        throw 'Missed missing participant'
    }catch{if(!$_.Exception.Message.StartsWith('Unknown contestant')){throw}}
    finally{$joins[1].event='participant.join'}
    # Keep event order intact while moving the first impact into the first
    # 500 ms, before spawn protection should expire. Restore all timestamps.
    $head=$events[0..($hit.seq-1)]
    $times=@($head.ms)
    try{
        foreach($e in $head){$e.ms=[Math]::Min([int]$e.ms,500)}
        $null=Read-BotOpening $game $events
        throw 'Missed damage during spawn protection'
    }catch{if(!$_.Exception.Message.StartsWith('Damage during spawn protection')){throw}}
    finally{for($k=0;$k -lt $head.Count;++$k){$head[$k].ms=$times[$k]}}
    foreach($change in @(
        @{row=$hit;key='value';value=101;expect='Invalid health debit'},
        @{row=$kill;key='actor';value=$events[$kill.seq-2].actor;expect='Unmatched frag'},
        @{row=$teamPoint;key='actor';value=$events[$kill.seq-2].actor;expect='Unmatched team point'},
        @{row=$winner;key='value';value=9;expect='Invalid ten-point finish'}
    )){
        $key=$change.key; $original=$change.row.$key
        try{
            $change.row.$key=$change.value
            $null=Read-BotOpening $game $events
            throw "Missed mutation $($change.expect)"
        }catch{if(!$_.Exception.Message.StartsWith($change.expect)){throw}}
        finally{$change.row.$key=$original}
    }
}

$games=@(Get-Content -Raw -LiteralPath "$root\Results.json"|ConvertFrom-Json|Where-Object case -like 'Match-*')
if(!$games.Count -or (!$Partial -and ($games.Count -lt 24 -or $games.Count%12))){throw 'Expected a complete Matches suite for at least two seeds'}
$seeds=@($games.seed|Sort-Object -Unique)
if(!$Partial -and $games.Count -ne 12*$seeds.Count){throw 'Each seed requires 12 distinct match cases'}
$builds=@($games.sha256|Select-Object -Unique)
if($builds.Count -ne 1 -or $builds[0] -notmatch '^[a-fA-F0-9]{64}$'){throw 'Expected one editor build'}
$matrix=@{}; $seen=@{}; $tested=$false
$matchesByCase=foreach($game in $games){
    $name=$game.case
    if('session' -notin $game.PSObject.Properties.Name -or
       $name -cnotmatch '^Match-(Foundry|PumpHouse|Spillway)-(DM|TDM)-(Normal|Hard)-[0-9]+$' -or
       $name -cne "Match-$($game.map)-$($game.mode)-$($game.difficulty)-$($game.seed)" -or
       $game.result -ne 'pass' -or $game.session -notmatch '^[A-Fa-f0-9]{32}$' -or $seen[$game.session] -or $matrix[$name]){
        throw "Invalid, failed or repeated case $name"
    }
    $seen[$game.session]=$true
    $log=Get-Content -LiteralPath "$root\$name\Game.log" -Raw
    $events=@(Get-Content -LiteralPath "$root\$name\Saved\Stats\$($game.session).jsonl"|ConvertFrom-Json)
    $cmd=[regex]::Match($log,'LogInit: Command Line: (.*)').Groups[1].Value.Trim()
    $runners='activeOnly' -in $game.PSObject.Properties.Name
    $activeOnly=$runners -and $game.activeOnly
    if(('-ActiveBotMatch' -in $cmd.Split(' ')) -ne $activeOnly -or
       ($activeOnly -and (!$log.Contains('RIVAL observer unpossessed=1 spectator=1') -or
           !$log.Contains('RIVAL complete players=4 observer=1 winner=')))){throw "Invalid benchmark observer for $name"}
    if($runners){
        if($game.runnerCount -ne 4 -or '-RunnerMatchProof' -notin $cmd.Split(' ') -or
           [regex]::Matches($log,'RIVAL runner id=').Count -ne 4){throw "Missing runner proof for $name"}
        foreach($id in 10001..10004){
            $slot=$id-10000-[int]$activeOnly
            $side=if($game.mode -eq 'TDM'){$slot%2}else{-1}
            if(!$log.Contains("RIVAL runner id=$id slot=$slot team=$side name=") -or
               @($events|Where-Object {$_.event -eq 'participant.join' -and $_.actor -eq $id -and $_.value -eq $side}).Count -ne 1){
                throw "Missing or inconsistent runner $id for $name"
            }
        }
    }
    if(!$cmd.Contains("?Arena=$($game.map)?Mode=$($game.mode)?Difficulty=$($game.difficulty)?Front=Match?Target=10?TimeLimit=600") -or
       "-BotSeed=$($game.seed)" -notin $cmd.Split(' ') -or !$cmd.Contains('-UseFixedTimeStep -FPS=60 ') -or
       !$log.Contains("STATS session=$($game.session)") -or !$log.Contains("STATS finished events=$($events.Count) dropped=0")){
        throw "Incorrect match settings or incomplete stream for $name"
    }
    try{
        $matrix[$name]=Read-BotOpening $game $events
        if($SelfTest -and !$tested -and $game.mode -eq 'TDM'){
            Test-OpeningRejections $game $events
            $tested=$true
        }
    }catch{throw "$name $($_.Exception.Message)"}
    $matrix[$name]
}
if(@($matchesByCase.ActiveOnly|Select-Object -Unique).Count -ne 1){throw 'Cannot compare different roster types'}
if(!$Partial -and $matchesByCase[0].ActiveOnly){
    foreach($mode in 'DM','TDM'){
        $contests=@($matchesByCase|Where-Object {$_.Mode -eq $mode -and $_.ScoringSides -ge 2})
        if(!$contests.Count){throw "No reciprocal scoring in $mode"}
    }
}
$pairs=foreach($seed in $seeds){foreach($mode in 'DM','TDM'){foreach($map in 'Foundry','PumpHouse','Spillway'){
    $normal=$matrix["Match-$map-$mode-Normal-$seed"]
    $hard=$matrix["Match-$map-$mode-Hard-$seed"]
    if(!$normal -or !$hard){
        if($Partial){continue}
        throw "Missing paired games for $map $mode $seed"
    }
    [pscustomobject]@{Mode=$mode;Map=$map;Seed=$seed;OpeningDeltaMs=$hard.OpeningMs-$normal.OpeningMs
        WinDeltaMs=$hard.WinnerMs-$normal.WinnerMs;UpgradedDelta=$hard.Upgraded-$normal.Upgraded
        PrismUseDelta=$hard.PrismUses-$normal.PrismUses;IdleDeathDelta=$hard.IdleDeaths-$normal.IdleDeaths}
}}}
$comparison=@()
if($ReferenceRun){
    if($ReferenceRun -eq $ReviewRun){throw 'Choose a separate reference run'}
    $baseline=& $PSCommandPath -ReviewRun $ReferenceRun -Partial -AsObject
    $comparison=@(foreach($current in $matchesByCase){
        $same=@($baseline.Games|Where-Object {$_.Mode -eq $current.Mode -and $_.Map -eq $current.Map -and
            $_.Difficulty -eq $current.Difficulty -and $_.Seed -eq $current.Seed})
        if($same.Count -ne 1 -or $same[0].Session -eq $current.Session){throw "No independent reference for $($current.Session)"}
        $old=$same[0]
        [pscustomobject]@{Mode=$current.Mode; Map=$current.Map; Seed=$current.Seed; Difficulty=$current.Difficulty
            OpeningDeltaMs=$current.OpeningMs-$old.OpeningMs; WinDeltaMs=$current.WinnerMs-$old.WinnerMs
            IdleDeathDelta=$current.IdleDeaths-$old.IdleDeaths; FirstSlot=$current.FirstSlot; PreviousSlot=$old.FirstSlot
            ReferenceActive=$old.ActiveOnly; CurrentActive=$current.ActiveOnly}
    })
}
if($AsObject){
    return [pscustomobject]@{Run=$ReviewRun;Build=$builds[0];Games=@($matchesByCase);HardMinusNormal=@($pairs)
        ReferenceRun=$ReferenceRun;AgainstReference=$comparison;SelfTest=$tested}
}
"Passed $($matchesByCase.Count) matches on $($builds[0]). Deltas are Hard minus Normal."
if($tested){'Rejected missing participant, early damage, invalid debit, same-side frag, wrong team scorer and premature win in memory.'}
$pairs|Format-Table -AutoSize
if($comparison.Count){
    "Current minus $ReferenceRun. Changes in roster or build may affect the result."
    $comparison|Format-Table Mode,Map,Seed,Difficulty,OpeningDeltaMs,WinDeltaMs,IdleDeathDelta,FirstSlot,PreviousSlot
}
foreach($mode in 'DM','TDM'){
    $rows=@($matchesByCase|Where-Object Mode -eq $mode)
    if(!$rows.Count){continue}
    $openings=@($rows|Where-Object AdjacentPrismOpener).Count
    $points=($rows.Points|Measure-Object -Sum).Sum
    $idle=($rows.IdleDeaths|Measure-Object -Sum).Sum
    "$mode idle deaths $idle/$points, same-tick Prism openings $openings/$($rows.Count), earliest damage $(($rows.EarliestDamageAgeMs|Measure-Object -Minimum).Minimum) ms after spawn"
}
