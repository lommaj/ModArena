# Offline. Join start assignments and score rows to the authority's session.
function Read-RivalContest([string]$Directory,[switch]$SelfTest){
    $meta=Get-Content -LiteralPath "$Directory\run.json" -Raw|ConvertFrom-Json
    if($meta.seed -notin 7919,9371 -or $meta.difficulty -cnotin 'Normal','Hard' -or
       $meta.sha256 -notmatch '^[a-f0-9]{64}$' -or !$meta.maps.Count){throw 'Invalid run header'}
    $seen=@{}
    $forward='forward' -in $meta.PSObject.Properties.Name -and $meta.forward
    $offset=[int]($meta.seed -eq 9371)
    $pace=if($meta.difficulty -ceq 'Hard'){490}else{365}
    foreach($map in $meta.maps){
        if($map -cnotin 'Foundry','PumpHouse','Spillway'){throw 'Invalid DM arena'}
        $dirPath="$Directory\$map"
        $text=Get-Content -LiteralPath "$dirPath\Game.log" -Raw
        $cmd=[regex]::Match($text,'LogInit: Command Line: ([^\r\n]+)').Groups[1].Value
        $blocks=[regex]::Split($text,'LogTemp: Display: STATS session=')
        if($text -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|MAPFALLBACK|MOD rejected' -or
           $forward -ne ('-RivalForward' -in $cmd.Split(' ')) -or
           ($forward -and $map -ne 'Foundry') -or (!$forward -and $text.Contains('RIVAL_FORWARD')) -or
           $cmd -match 'ActiveBotMatch|RunnerMatchProof|BotSupplyProof|BotMatch|NoTeamBots' -or
           !$cmd.Contains("?Arena=$($map)?Mode=DM?Difficulty=$($meta.difficulty)?Profile=Foundry?Front=Match?BotSlots=4?Target=10?TimeLimit=600 ") -or
           '-RotationScoring' -notin $cmd.Split(' ') -or "-BotSeed=$($meta.seed)" -notin $cmd.Split(' ') -or
           $blocks.Count -ne 6 -or [regex]::Matches($text,'RIVAL_ROTATION passed').Count -ne 1 -or
           @(Get-ChildItem -LiteralPath "$dirPath\Saved\Stats" -Filter '*.jsonl' -File).Count -ne 5){
            throw "$map requires five complete sessions with a single successful wrap"
        }
        $layout=@{}
        for($round=0;$round -lt 5;++$round){
            $block=$blocks[$round+1]
            $session=[regex]::Match($block,'^[A-F0-9]{32}').Value
            $start=[regex]::Match($block,"RIVAL_CONTEST start round=$round local=(\d+) pace=$pace\b")
            $finish=[regex]::Match($block,"RIVAL_CONTEST result round=$round winner=(1000[1-4])\b")
            $entries=[regex]::Matches($block,'RIVAL_CONTEST entry id=(\d+) home=(\d) x=(-?[\d.]+) y=(-?[\d.]+) prism=([\d.]+)')
            $where="$map round $round"
            if(!$session -or $seen[$session] -or !$start.Success -or !$finish.Success -or $entries.Count -ne 5 -or
               !$block.Contains("RIVAL_ROTATION checked map=$map round=$round seed=$($meta.seed) rivals=4 human=1") -or
               !$block.Contains('FRONT live DM players=1 opponents=4') -or
               [regex]::Matches($block,'RIVAL runner id=').Count -ne 4){throw "Missing start or finish in $where"}
            $seen[$session]=$true
            $local=[int]$start.Groups[1].Value
            $homes=@{}
            $prismDistance=@{}
            foreach($entry in $entries){
                $id=[int]$entry.Groups[1].Value
                $lane=[int]$entry.Groups[2].Value
                if($homes.ContainsKey($id) -or $homes.ContainsValue($lane)){throw "Duplicate entry in $where"}
                if($id -eq $local){
                    if($id -ge 10001 -or $lane){throw "Player changed start in $where"}
                }else{
                    $slot=$id-10000
                    if($slot -notin 1..4 -or $lane -ne (1+($slot-1+$round+$offset)%4) -or
                       !$block.Contains("RIVAL runner id=$id slot=$slot team=-1 ") -or
                       !$block.Contains("RIVAL_ROTATION round=$round id=$id slot=$slot home=$lane")){
                        throw "Unexpected rival identity, side or physical start in $where"
                    }
                }
                $signature=$entry.Value.Substring($entry.Value.IndexOf(' x='))
                if($round -and $layout[$lane] -cne $signature){throw "Start geometry changed in $where"}
                $layout[$lane]=$signature
                $homes[$id]=$lane
                $prismDistance[$id]=[double]$entry.Groups[5].Value
            }
            $events=@(Get-Content -LiteralPath "$dirPath\Saved\Stats\$session.jsonl"|ConvertFrom-Json)
            if(!$block.Contains("STATS finished events=$($events.Count) dropped=0") -or
               $events[0].event -ne 'round.open' -or $events[1].event -ne 'mod.active' -or $events[1].value -ne 10 -or
               $events[2].event -ne 'rules.switches' -or $events[2].value -or $events[-1].event -ne 'round.close'){
                throw "Incomplete telemetry or changed target in $where"
            }
            $winner=[int]$finish.Groups[1].Value
            $row=Read-RivalScores $events $map $round $session $local $homes $prismDistance $winner
            if($forward){
                $down=[regex]::Match($block,"RIVAL_FORWARD W down round=$round ms=(\d+)")
                $up=[regex]::Match($block,"RIVAL_FORWARD W up round=$round ms=(\d+) x=(-?[\d.]+)")
                $sample=[regex]::Match($block,"RIVAL_FORWARD sampled round=$round ms=(\d+) alive=(\d) closest=([\d.]+) gap=([\d.]+)")
                if(!$down.Success -or !$up.Success -or !$sample.Success -or $down.Index -ge $up.Index -or
                   $up.Index -ge $sample.Index -or [regex]::Matches($block,'RIVAL_FORWARD ').Count -ne 3){
                    throw "Expected one W press, release and sample in $where"
                }
                $pressMs=[int]$down.Groups[1].Value
                $releaseMs=[int]$up.Groups[1].Value
                $sampleMs=[int]$sample.Groups[1].Value
                $survived=[bool][int]$sample.Groups[2].Value
                $closest=[double]$sample.Groups[3].Value
                $fatal=@($events|Where-Object {$_.event -eq 'score.deaths' -and $_.actor -eq $local -and $_.ms -le $sampleMs})
                if($pressMs -gt 34 -or $releaseMs -lt 982 -or $releaseMs -gt 2060 -or
                   $sampleMs -lt 2400 -or $sampleMs -gt 2420 -or $survived -ne (!$fatal.Count) -or
                   ($survived -and $releaseMs -lt 2040) -or $closest -gt $prismDistance[$local]-150.){
                    throw "Forward motion, release or first-life telemetry failed in $where"
                }
                $row|Add-Member -NotePropertyMembers @{
                    Wms=$releaseMs-$pressMs;AliveAtSample=$survived;ClosestCm=$closest
                    SampleGapCm=[double]$sample.Groups[4].Value;SampleMs=$sampleMs
                    LocalPrism=($row.PrismActor -eq $local -and $row.PrismMs -le $sampleMs)
                }
            }
            $row
            if($SelfTest -and !$round){
                Test-RivalScoreRejections $events $map $session $local $homes $prismDistance $winner
            }
        }
    }
}

function Read-RivalScores($Events,$Map,$Round,$Session,$Local,$Homes,$Distance,$Winner){
    $where="$Map round $Round"
    $players=@{}
    $seq=0; $ms=0; $grants=0; $points=0; $botDeaths=0; $upgraded=0
    $first=$null; $winnerEvent=$null; $pickup=$null; $prism=$null; $damage=$null; $last=$null
    foreach($e in $Events){
        if($e.seq -ne (++$seq) -or $e.version -ne 1 -or $e.session -cne $Session -or $e.ms -lt $ms -or
           $e.map -cne $Map -or $e.profile -cne 'FOUNDRY'){throw "Invalid stats row $seq in $where"}
        $ms=$e.ms
        $id=[int]$e.actor
        $p=$players[$id]
        if($last -and $last.event -eq 'score.deaths' -and $e.event -ne 'score.frags'){throw "Orphan death in $where"}
        if($winnerEvent -and $e.event -notin 'participant.leave','round.close'){throw "Action after victory in $where"}
        switch($e.event){
            'participant.join' {
                if($p -or !$Homes.ContainsKey($id) -or $e.value -ne -1){throw "Invalid join in $where"}
                $players[$id]=@{life=0;spawn=0;active=$false;deaths=0;score=0;last=$null;owned=@{}}
            }
            'participant.leave' {
                if(!$winnerEvent -or $id -ne $Local -or $seq -ne $Events.Count-1){throw "Unexpected departure in $where"}
            }
            'participant.spawn' {
                if(!$p -or $p.active -or $e.value -ne $p.life+1){throw "Invalid spawn in $where"}
                $p.active=$true;$p.spawn=$ms;$p.life=$e.value;$p.last=$null;$p.owned=@{};$p.hp=100
            }
            'participant.fall' {
                if(!$p -or !$p.active -or $p.life -ne $e.value){throw "Invalid fall in $where"}
                $p.active=$false
            }
            'pickup.gear' {
                if(!$p -or !$p.active -or $e.value -notin 1..8){throw "Invalid grant in $where"}
                $p.owned[[int]$e.value]=$true
                ++$grants
                if(!$pickup){$pickup=$e}
                if(!$prism -and $e.value -eq 7){$prism=$e}
            }
            'pickup.health' {
                if(!$p -or !$p.active -or $e.value -ne [Math]::Min(35,100-$p.hp)){throw "Invalid heal in $where"}
                $p.hp+=$e.value
            }
            'gear.use' {
                if(!$p -or !$p.active -or $id -eq $Local -or ($e.value -and !$p.owned[[int]$e.value])){throw "Invalid action in $where"}
                $p.last=$e
                if($e.value){++$upgraded}
            }
            'impact.damage' {
                if(!$p -or !$p.active -or $ms-$p.spawn -lt 982 -or $e.value -le 0 -or $e.value -gt $p.hp){
                    throw "Invalid or protected damage in $where"
                }
                $p.hp-=$e.value
                if(!$p.hp -and ($seq -eq $Events.Count -or $Events[$seq].event -ne 'score.deaths')){
                    throw "Missing death in $where"
                }
                if(!$damage){$damage=$e}
            }
            'score.deaths' {
                if(!$p -or !$p.active -or $p.hp -or $last.event -ne 'impact.damage' -or $last.actor -ne $id -or
                   $last.ms -ne $ms -or $e.value -ne (++$p.deaths)){throw "Unmatched death in $where"}
                $p.active=$false
                if($id -ne $Local){++$botDeaths}
            }
            'score.frags' {
                if(!$p -or $id -eq $Local -or $last.actor -eq $id -or $last.event -ne 'score.deaths' -or
                   $last.ms -ne $ms -or $e.value -ne (++$p.score) -or $e.value -gt 10){throw "Unmatched frag in $where"}
                ++$points
                if(!$first){
                    $first=$e
                    $victim=[int]$last.actor
                    $action=$p.last
                }
            }
            'score.team' {throw "Unexpected team score in $where"}
            'round.win' {
                if($id -ne $Winner -or $last.event -ne 'score.frags' -or $last.actor -ne $id -or
                   $last.ms -ne $ms -or $e.value -ne 10 -or $p.score -ne 10){throw "Bad ten-point finish in $where"}
                $winnerEvent=$e
            }
        }
        $last=$e
    }
    if($players.Count -ne 5 -or @($players.Values|Where-Object life -lt 1).Count -or !$winnerEvent -or
       !$botDeaths -or !$upgraded -or !$pickup -or !$damage -or !$first -or !$action -or
       @($players.Values|Where-Object score -eq 10).Count -ne 1){throw "Incomplete contest in $where"}
    # A rematch allocates a new local player ID and closes its old controller
    # after victory. Compare gameplay through the winning point, in event order.
    $timeline=foreach($e in $Events){
        $actor=if($e.actor -eq $Local){'local'}else{[string]$e.actor}
        "$($e.ms)|$($e.event)|$actor|$($e.value)"
        if($e.event -eq 'round.win'){break}
    }
    $bytes=[Text.Encoding]::UTF8.GetBytes(($timeline -join [char]10))
    [pscustomobject]@{
        GameplaySHA256=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes))
        Map=$Map;Round=$Round;Session=$Session;PickupMs=$pickup.ms;PickupSlot=$pickup.value
        PickupActor=$pickup.actor;PickupHome=$Homes[[int]$pickup.actor]
        PrismActor=$(if($prism){$prism.actor});PrismMs=$(if($prism){$prism.ms})
        PrismHome=$(if($prism){$Homes[[int]$prism.actor]});PrismDistanceCm=$(if($prism){$Distance[[int]$prism.actor]})
        FirstDamageMs=$damage.ms;OpeningMs=$first.ms;Opener=$first.actor;Home=$Homes[[int]$first.actor]
        Victim=$victim;VictimHome=$Homes[$victim];Slot=$action.value
        AdjacentPrism=($action.value -eq 7 -and $action.seq -eq $first.seq-3 -and $action.ms -eq $first.ms)
        Winner=$Winner;WinnerHome=$Homes[$Winner];WinMs=$winnerEvent.ms
        Scores=(@(10001..10004|ForEach-Object {$players[$_].score}) -join '/')
        Points=$points;RivalDeaths=$botDeaths;Pickups=$grants;Upgraded=$upgraded
    }
}

function Test-RivalScoreRejections($Events,$Map,$Session,$Local,$Homes,$Distance,$Winner){
    # Mutate a single in-memory field and restore it even on an audit error.
    $changes=@(
        @('participant.join','value',1,'Invalid join'),
        @('participant.spawn','value',2,'Invalid spawn'),
        @('impact.damage','value',0,'Invalid or protected damage'),
        @('gear.use','actor',$Local,'Invalid action'),
        @('score.frags','value',3,'Unmatched frag'),
        @('round.win','value',9,'Bad ten-point finish'),
        @('round.close','seq',0,'Invalid stats row')
    )
    foreach($change in $changes){
        $kind,$key,$wrong,$reason=$change
        $row=$Events|Where-Object event -eq $kind|Select-Object -First 1
        $original=$row.$key
        $row.$key=$wrong
        try{
            $null=Read-RivalScores $Events $Map 0 $Session $Local $Homes $Distance $Winner
            throw "Audit accepted corrupted $kind"
        }catch{
            if(!$_.Exception.Message.StartsWith($reason)){throw}
        }finally{$row.$key=$original}
    }
    Write-Host "PASS $Map rejected seven corruptions in memory."
}
