# Offline companion to TestRivalOpenings.ps1. Read-RivalContest must validate
# both journals before we pair them. Do not infer a target from a damage row.
function Read-RivalPatrol([string]$Block,$Starts,$Row){
    # The first (cross-map) experiment logged just goalX. Retain the original
    # checks on that build, including the two controls where it regressed.
    $extended=$Block.Contains(' goalY=')
    $suffix=if($extended){' goalY=(-?\d+\.\d+) lane=(-?\d+)'}else{''}
    $routes=[regex]::Matches($Block,'RIVAL_PATROL id=(\d+) home=(\d+) goalX=(-?\d+\.\d+)'+$suffix+'(?=\s|$)')
    $looks=[regex]::Matches($Block,'RIVAL_SIGHT id=(\d+) target=(\d+) ms=(\d+) x=(-?\d+\.\d+) y=(-?\d+\.\d+) range=(\d+\.\d+)')
    if($routes.Count -ne 4 -or $looks.Count -ne 4 -or [regex]::Matches($Block,'RIVAL_(PATROL|SIGHT) ').Count -ne 8){
        throw "Expected four real routes and four first target selections in $($Row.Session)"
    }
    $extent=switch($Row.Map){Foundry{960} PumpHouse{1800} Spillway{1750}}
    $detail=foreach($lane in 1..4){
        $src=$Starts[$lane]
        $route=@($routes|Where-Object {[int]$_.Groups[1].Value -eq $src.id})
        $sight=@($looks|Where-Object {[int]$_.Groups[1].Value -eq $src.id})
        if($route.Count -ne 1 -or $sight.Count -ne 1 -or $route[0].Index -ge $sight[0].Index -or
            [int]$route[0].Groups[2].Value -ne $lane){throw "Unmatched patrol at home $lane in $($Row.Session)"}
        $goal=[double]$route[0].Groups[3].Value
        $corner=-1
        $goalY=0
        if($extended){
            $goalY=[double]$route[0].Groups[4].Value
            $corner=[int]$route[0].Groups[5].Value
            if($Row.Map -eq 'Foundry'){
                if($corner -notin 2..5 -or $goal -ne @(950,-950,950,-950)[$corner-2] -or
                   $goalY -ne @(530,-530,-530,530)[$corner-2]){throw "Invalid opening lane from home $lane"}
            }elseif($corner -ne -1 -or $goalY -ne 0 -or $goal -ne ($extent*(1-2*($lane%2)))){
                throw "Unexpected patrol change on $($Row.Map) home $lane"
            }
        }elseif([math]::Abs($goal) -ne $extent -or $goal*$src.x -ge 0){throw "Patrol did not aim across the arena from $lane"}
        $g=$sight[0].Groups
        $target=@($Starts.Values|Where-Object {$_.id -eq [int]$g[2].Value})
        $ms=[int]$g[3].Value
        $range=[double]$g[6].Value
        if($target.Count -ne 1 -or $target[0].lane -eq $lane -or $ms -lt 982 -or $ms -gt $Row.WinMs -or $range -gt 2650){
            throw "Invalid first target at home $lane in $($Row.Session)"
        }
        [pscustomobject]@{lane=$lane;id=$src.id;extended=$extended;corner=$corner;goalX=$goal;goalY=$goalY
            targetHome=$target[0].lane;ms=$ms;x=[double]$g[4].Value;y=[double]$g[5].Value;range=$range}
    }
    if($extended -and $Row.Map -eq 'Foundry' -and @($detail.corner|Sort-Object -Unique).Count -ne 4){
        throw "Two rivals assigned the same opening lane in $($Row.Session)"
    }
    # Require actual movement from at least one start. Item detours, collisions
    # and sight can interrupt the intended lane, so do not prescribe every path.
    if(!@($detail|Where-Object {
        $initial=$Starts[$_.lane]
        $dx=$_.goalX-$initial.x
        $dy=$_.goalY-$initial.y
        ($_.x-$initial.x)*$dx+($_.y-$initial.y)*$dy -gt 100*[math]::Sqrt($dx*$dx+$dy*$dy)
    }).Count){
        throw "No observed progress toward any patrol goal in $($Row.Session)"
    }
    $detail
}

function Read-RivalExposure($Path,$Row,[string]$Block,[switch]$Patrol,[switch]$SelfTest){
    $starts=@{}
    foreach($entry in [regex]::Matches($Block,'RIVAL_CONTEST entry id=(\d+) home=(\d) x=(-?[\d.]+) y=(-?[\d.]+) prism=([\d.]+)')){
        $g=$entry.Groups
        $lane=[int]$g[2].Value
        $starts[$lane]=@{lane=$lane;id=[int]$g[1].Value;x=[double]$g[3].Value;y=[double]$g[4].Value;distance=[double]$g[5].Value}
    }
    $layout=foreach($lane in 0..4){
        $s=$starts[$lane]
        $who=if($lane){$s.id}else{'local'}
        "$who/$($s.x)/$($s.y)/$($s.distance)"
    }
    $events=@(Get-Content -LiteralPath "$Path\$($Row.Map)\Saved\Stats\$($Row.Session).jsonl"|ConvertFrom-Json)
    $death=@($events|Where-Object {$_.event -eq 'score.deaths' -and $_.actor -eq $starts[0].id})
    $alive=!$death.Count -or $death[0].ms -gt 2417
    if($death.Count -ne ($Row.Points-$Row.RivalDeaths) -or
       ('AliveAtSample' -in $Row.PSObject.Properties.Name -and $alive -ne $Row.AliveAtSample)){
        throw "Local life ledger inconsistent in $($Row.Session)"
    }
    $data=[pscustomobject]@{Signature=$layout -join '|';Session=$Row.Session;Alive2417=$alive;LocalDeaths=$death.Count
        Points=$Row.Points;FirstVictim=$Row.VictimHome;FirstEclipse=($Row.PickupSlot -eq 8)
        PickupHome=$Row.PickupHome;PickupSlot=$Row.PickupSlot;PickupMs=$Row.PickupMs
        OpeningMs=$Row.OpeningMs;OpenerHome=$Row.Home;WinnerHome=$Row.WinnerHome;FinishMs=$Row.WinMs}
    if($Patrol){
        $routes=@(Read-RivalPatrol $Block $starts $Row)
        $data|Add-Member -NotePropertyName Patrol -NotePropertyValue $routes
        if($SelfTest -and !$Row.Round){
            foreach($bad in @(
                ($Block -creplace 'goalX=-?\d+\.\d+','goalX=0.0'),
                ($Block -creplace '(RIVAL_SIGHT id=\d+ target=)\d+','$1-1'),
                ($Block -creplace '(RIVAL_SIGHT id=\d+ target=\d+ ms=)\d+','120')
            )){
                $caught=$false
                try{$null=Read-RivalPatrol $bad $starts $Row}catch{$caught=$true}
                if(!$caught){throw "Invalid patrol evidence accepted in $($Row.Session)"}
            }
        }
    }
    $data
}

function Measure-RivalWrap($Path,$Games,$Series,[switch]$RequireFullReplay){
    $map=$Games[0].Map
    $prefix=[math]::Max(2417,[math]::Max([int]$Games[0].OpeningMs,[int]$Games[4].OpeningMs))
    $exact=$Games[0].GameplaySHA256 -ceq $Games[4].GameplaySHA256
    $report=[pscustomobject]@{Map=$map;Build=$Series;PrefixMs=$prefix;FullReplay=$exact
        FirstDifferenceMs=$null;FirstEvent=$null;RepeatEvent=$null}
    if(!$exact){
        # Compare all events in order through the winning score. The local
        # actor receives a new ID on travel, the four rival IDs never change.
        $journal=@{}
        foreach($r in 0,4){
            $events=Get-Content -LiteralPath "$Path\$map\Saved\Stats\$($Games[$r].Session).jsonl"|ConvertFrom-Json
            $localId=($events|Where-Object event -eq 'participant.join'|Where-Object actor -lt 10001).actor
            $journal[$r]=@(foreach($e in $events){
                $actor=if($e.actor -eq $localId){'local'}else{$e.actor}
                "$($e.ms)|$($e.event)|$actor|$($e.value)"
                if($e.event -eq 'round.win'){break}
            })
        }
        $limit=[math]::Min($journal[0].Count,$journal[4].Count)
        $i=0
        while($i -lt $limit -and $journal[0][$i] -ceq $journal[4][$i]){$i++}
        if($i -eq $limit){throw "Inconsistent gameplay hashes in $map"}
        $report.FirstEvent=$journal[0][$i]
        $report.RepeatEvent=$journal[4][$i]
        $report.FirstDifferenceMs=[math]::Min([int]$report.FirstEvent.Split('|')[0],[int]$report.RepeatEvent.Split('|')[0])
        if($report.FirstDifferenceMs -le $prefix -or $RequireFullReplay){
            throw "$Series $map diverged on wrap at $($report.FirstDifferenceMs) ms. $($report.FirstEvent) vs $($report.RepeatEvent)"
        }
    }
    $report
}

function Compare-RivalOpenings([string]$Reference,[string]$Candidate,$Rows,[switch]$RequirePrismDelay,[switch]$SelfTest,[switch]$RequireFullReplay){
    $old=Get-Content -LiteralPath "$Reference\run.json" -Raw|ConvertFrom-Json
    $new=Get-Content -LiteralPath "$Candidate\run.json" -Raw|ConvertFrom-Json
    $forward='forward' -in $new.PSObject.Properties.Name -and $new.forward
    if($old.seed -ne $new.seed -or $old.difficulty -cne $new.difficulty -or
        $forward -ne ('forward' -in $old.PSObject.Properties.Name -and $old.forward) -or
        $old.sha256 -eq $new.sha256 -or @($new.maps|Sort-Object -Unique).Count -ne $new.maps.Count){
        throw 'Use distinct editor builds with identical seed, difficulty and movement and one rotation per map'
    }
    $baseline=@(Read-RivalContest $Reference -SelfTest:$SelfTest)
    $pairs=@()
    $summary=@()
    $replay=@()
    foreach($map in $new.maps){
        $sets=@{}
        foreach($series in 'Before','After'){
            if($series -eq 'Before'){$path=$Reference;$source=$baseline}else{$path=$Candidate;$source=$Rows}
            $games=@($source|Where-Object Map -ceq $map)
            if($games.Count -ne 5){throw "Missing rotation in $series $map"}
            $replay+=Measure-RivalWrap $path $games $series -RequireFullReplay:$RequireFullReplay
            if($RequirePrismDelay -and $map -eq 'Foundry'){
                $grants=@($games|Where-Object {$null -ne $_.PrismMs})
                if(!$grants.Count -or @($grants|Where-Object PrismMs -lt 2250).Count){throw "Missing delayed Prism in $series"}
            }
            $blocks=[regex]::Split((Get-Content -Raw -LiteralPath "$path\$map\Game.log"),'LogTemp: Display: STATS session=')
            $observed=foreach($i in 0..4){
                Read-RivalExposure $path $games[$i] $blocks[$i+1] -Patrol:($series -eq 'After') -SelfTest:$SelfTest
            }
            if($series -eq 'After' -and ($observed[0].Patrol|ConvertTo-Json -Compress) -cne ($observed[4].Patrol|ConvertTo-Json -Compress)){
                throw "First targets or routes changed on wrap in $map"
            }
            if($series -eq 'After' -and $observed[0].Patrol[0].extended){
                if($map -eq 'Foundry'){
                    foreach($id in 10001..10004){
                        $visits=@($observed.Patrol|Where-Object id -eq $id)
                        if($visits.Count -ne 5 -or @($visits.corner|Sort-Object -Unique).Count -ne 1){
                            throw "Opening lane changed with physical start for rival $id"
                        }
                    }
                }else{
                    $original=@($baseline|Where-Object Map -ceq $map)
                    if(($original.GameplaySHA256 -join '/') -cne ($games.GameplaySHA256 -join '/')){
                        throw "Control gameplay changed on $map"
                    }
                }
            }
            $set=$observed[0..3]
            $sets[$series]=$set
            $summary+=[pscustomobject]@{Map=$map;Build=$series
                FirstVictim=@($set|Where-Object FirstVictim -eq 0).Count
                FirstEclipse=@($set|Where-Object FirstEclipse).Count
                Alive2417=@($set|Where-Object Alive2417).Count
                LocalDeaths=($set|Measure-Object LocalDeaths -Sum).Sum
                Points=($set|Measure-Object Points -Sum).Sum
                MeanFirstMs=[math]::Round(($set|Measure-Object OpeningMs -Average).Average,1)
                MeanFinishMs=[math]::Round(($set|Measure-Object FinishMs -Average).Average,1)
                OpenerHomes=($set.OpenerHome -join '/');WinnerHomes=($set.WinnerHome -join '/')}
        }
        foreach($i in 0..3){
            $a=$sets.Before[$i]
            $b=$sets.After[$i]
            if($a.Signature -cne $b.Signature -or $a.Session -eq $b.Session){throw "Mismatched starts or reused session on $map round $i"}
            $pairs+=[pscustomobject]@{Map=$map;Round=$i;PatrolX=$b.Patrol.goalX -join '/';FirstTargets=$b.Patrol.targetHome -join '/'
                LocalFocus=@($b.Patrol|Where-Object {$_.targetHome -eq 0 -and $_.ms -le $b.OpeningMs}).Count
                BeforeVictim=$a.FirstVictim;AfterVictim=$b.FirstVictim;BeforeFirstMs=$a.OpeningMs;AfterFirstMs=$b.OpeningMs
                Before=$a;After=$b}
        }
    }
    [pscustomobject]@{reference=Split-Path $Reference -Leaf;candidate=Split-Path $Candidate -Leaf
        beforeSHA=$old.sha256;afterSHA=$new.sha256;seed=$new.seed;difficulty=$new.difficulty;forward=$forward
        summary=$summary;rounds=$pairs;replay=$replay}
}
