# Check the final, flushed server streams independently of the mid-game
# samples. Keep this function read-only on disk so saved runs can be replayed.
function Confirm-ShippingHistory($Report,[string]$Directory,[string]$ImageTag,[string]$Mode='DM'){
    if($Mode -notin 'DM','TDM','FREEZE','INSTAFREEZE','INSTAGIB','CTF','RELAY','SURGE','SALTRUN','CIRCUIT'){throw 'Unknown game mode'}
    $rules=Get-ShippingRules $Mode $Report.arena
    $catalogPack=$Report['reviewed'] -and $Report.reviewed.profile -cin 'Community_CrestDuel','Community_GlyphDuel','Community_TempoDuel','Community_CadenceDuel'
    if($catalogPack){$rules.profile=$Report.reviewed.profile}
    elseif($Report['reviewed']){$rules.profile='Community_ProofTail'}
    $log="$Directory\Server.log"
    $final=Get-Content -LiteralPath $log -Raw
    $Report.actorChannelFailures=[regex]::Matches($final,'(?i)Actor channel failed').Count
    if($Report.actorChannelFailures){
        $debugger=[regex]::Matches($final,'Actor channel failed:[^\r\n]*GameplayDebuggerCategoryReplicator').Count
        if($ImageTag -cne 'qa-shipping' -or $debugger -ne $Report.actorChannelFailures){
            throw 'Server reported an actor channel failure'
        }
        Write-Warning 'The Development server attempted to replicate gameplay-debugger actors to Shipping clients.'
    }
    $sessions=[regex]::Split($final,'STATS session=')
    $folder="$Directory\Server.stats"
    $files=@(Get-ChildItem -LiteralPath $folder -Filter '*.jsonl' -File)
    $replacementRun=$null -ne $Report.replacement
    $names=if($replacementRun){'First','Third'}else{'First','Second'}
    $isFreeze=$Mode -in 'FREEZE','INSTAFREEZE'
    $isTeam=$isFreeze -or $Mode -in 'TDM','CTF','RELAY','SALTRUN'
    $expectedScore=if($isFreeze){('objective.freeze,score.team,'*$rules.goal)+'round.win'}
        elseif($isTeam){'score.deaths,score.frags,score.team,round.win'}
        else{'score.deaths,score.frags,round.win'}
    if($Report.rounds.Count -ne 2 -or $sessions.Count -ne 4 -or $files.Count -ne 3 -or
        [regex]::Matches($final,$rules.stage).Count -ne 3){
        throw "Expected two $($rules.arena) $Mode matches and a fresh two-seat waiting room"
    }
    if([regex]::Matches($final,"LOCATION $($rules.arena) practice=0\b").Count -ne 3 -or
       [regex]::Matches($final,"Game class is '$($rules.class)'").Count -ne 3){throw 'Map or game class changed after travel'}
    $server=[ordered]@{logSha256=(Get-FileHash -LiteralPath $log).Hash;mode=$Mode;arena=$rules.arena;goal=$rules.goal
        joins=[regex]::Matches($final,'LogNet: Join succeeded:').Count
        denials=[regex]::Matches($final,'PreLogin failure:').Count
        sessions=@();events=0}
    $Report.server=$server
    for($index=0;$index -lt 3;$index++){
        $part=$sessions[$index+1]
        if($part -notmatch '^([0-9a-fA-F]{32})\b'){throw 'Invalid server session ID'}
        $session=$Matches[1]
        $file=$files|Where-Object BaseName -ceq $session
        if(!$file -or ($server.sessions|Where-Object session -eq $session)){throw "Missing or reused session $session"}
        $rows=@(Get-Content -LiteralPath $file.FullName|ConvertFrom-Json)
        if($part -notmatch 'STATS finished events=(\d+) dropped=0\b' -or [int]$Matches[1] -ne $rows.Count -or
            $rows[0].event -ne 'round.open' -or $rows[-1].event -ne 'round.close' -or
            $rows[1].event -ne 'mod.active' -or $rows[1].value -ne $rules.goal -or
            $rows[2].event -ne 'rules.switches' -or $rows[2].value -ne $rules.bits){
            throw "Incomplete or unexpected server stream for $session"
        }
        $roster=[ordered]@{}
        $seq=0
        $ms=0
        foreach($entry in $rows){
            # Foundry normally grants stock slots 7 and 8 on the approach.
            # The reviewed fixture catalogs permit only Tide and Nova pickups. Both players keep Pulse selected.
            if($catalogPack -and (($entry.event -eq 'pickup.gear' -and $entry.value -notin 1,2) -or
               ($entry.event -eq 'gear.use' -and $entry.value -ne 0))){
                throw "Unexpected reviewed catalog pickup or active slot in $session"
            }
            if($entry.version -ne 1 -or $entry.session -cne $session -or $entry.seq -ne (++$seq) -or
                $entry.ms -lt $ms -or $entry.map -cne $rules.arena -or $entry.profile -cne $rules.profile.ToUpperInvariant()){
                throw "Invalid server timeline in $session at event $($entry.seq)"
            }
            $ms=$entry.ms
            $key=[string]$entry.actor
            if($entry.event -eq 'participant.join'){
                if($entry.actor -lt 0 -or $roster.Contains($key) -or $ms -ne 0){throw "Invalid join in $session"}
                $roster[$key]=[ordered]@{actor=$entry.actor;joinSeq=$seq;leaveSeq=0;spawns=0;uses=0;damageTaken=0;frags=0;deaths=0}
                if($isTeam){
                    if($entry.value -notin 0,1){throw "Missing team on join in $session"}
                    $roster[$key].team=$entry.value
                }
            }
            if($isTeam -and $entry.event -eq 'participant.team'){
                throw "Unexpected team change in two-seat room $session"
            }
            if($entry.actor -lt 0){continue}
            $player=$roster[$key]
            if(!$player -or $player.leaveSeq){throw "Event outside participant lifetime in $session at $seq"}
            switch($entry.event){
                'participant.spawn' {$player.spawns++}
                'participant.leave' {$player.leaveSeq=$seq}
                'gear.use' {$player.uses++}
                'impact.damage' {$player.damageTaken+=$entry.value}
                'score.frags' {$player.frags=$entry.value}
                'score.deaths' {$player.deaths=$entry.value}
            }
        }
        $changing=$replacementRun -and $index -eq 0
        $expected=2+[int]$changing
        if($roster.Count -ne $expected -or ($roster.Values|Where-Object {!$_.leaveSeq -or !$_.spawns}) -or
            [regex]::Matches($part,'LogNet: Join succeeded:').Count -ne $expected -or
            [regex]::Matches($part,'SESSION joined slot=0 players=1').Count -ne 1 -or
            [regex]::Matches($part,'SESSION joined slot=1 players=2').Count -ne ($expected-1)){
            throw "Incomplete two-seat roster for $session"
        }
        if($isTeam){
            # Include the final waiting room, where no player should vote.
            $sides=@($roster.Values|ForEach-Object team)
            if($sides[0] -eq $sides[1] -or ($changing -and $sides[1] -ne $sides[2])){
                throw "Unbalanced room or wrong replacement team in $session"
            }
        }
        $server.events+=$rows.Count
        $server.sessions+=[ordered]@{session=$session;sequence=$index+1;map=$rows[0].map;profile=$rows[0].profile
            streamSha256=(Get-FileHash -LiteralPath $file.FullName).Hash;joins=$roster.Count;participants=@($roster.Values)
            timeline=@($rows|Select-Object seq,ms,event,actor,value)}
        if($index -eq 2){
            $allowed=@('round.open','mod.active','rules.switches','participant.join','participant.spawn','participant.leave','round.close')
            if($Mode -eq 'RELAY'){$allowed+='relay.role'}
            if($ms -ne 0 -or $part -match 'ROOM dedicated (ready|countdown|rematch)|FRONT live' -or
                ($rows|Where-Object event -notin $allowed)){
                throw 'Unexpected gameplay in the fresh room'
            }
            $Report.finalRoom=$session
            continue
        }
        $record=$Report.rounds[$index]
        $votes=@([regex]::Matches($part,'ROOM dedicated ready id=(\d+) value=1')|ForEach-Object {[int]$_.Groups[1].Value})
        if($record.session -cne $session -or $votes.Count -ne 2 -or $votes[0] -eq $votes[1] -or
            ($votes -join ',') -ne ($record.voters -join ',') -or $record.winner -ne $names[$index] -or
            $record.winnerId -ne $votes[$index] -or $record.opponentId -ne $votes[1-$index] -or
            (!$rules.special -and $record.victimId -ne $record.opponentId)){
            throw "Server vote order or winner changed for $session"
        }
        $times=foreach($marker in 'ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1',"FRONT live $($rules.playlist) players=2 opponents=0",'ROOM dedicated rematch players=2'){
            $pairs=[regex]::Matches($part,"(?m)^\[([0-9.:-]+)\].*$marker\b")
            if($pairs.Count -ne 1){throw "Expected one timestamp for $marker in $session"}
            [datetime]::ParseExact($pairs[0].Groups[1].Value,'yyyy.MM.dd-HH.mm.ss:fff',[CultureInfo]::InvariantCulture)
        }
        $record.countdownMs=($times[1]-$times[0]).TotalMilliseconds
        $record.resultsMs=($times[2]-$times[1]).TotalMilliseconds-$record.winMs
        # Inter-round warmups pause the replicated match clock.
        if($isFreeze){$record.resultsMs-=2000*($rules.goal-1)}
        if($record.countdownMs -lt 2600 -or $record.countdownMs -gt 4000 -or $record.resultsMs -lt 14500 -or $record.resultsMs -gt 18000){
            throw "Unexpected countdown or results duration in $session"
        }
        if($changing){
            $ids=@($roster.Values|ForEach-Object actor)
            $departed=$roster[[string]$ids[1]]
            if($ids[0] -ne $votes[0] -or $ids[2] -ne $votes[1] -or
                $departed.leaveSeq -ge $roster[[string]$ids[2]].joinSeq -or $rows[$departed.leaveSeq-1].ms -ne 0){
                throw 'Unexpected admission, carried-over player or gameplay before replacement'
            }
            $departed.client='Second'
            $Report.replacement.departedId=$departed.actor
            $Report.replacement.admittedId=$ids[2]
        }
        if($rules.special){
            Confirm-ShippingObjective $rows $record $Mode $part -Armor:([bool]$Report['armor'])
            foreach($seat in 0,1){
                $participant=$roster[[string]$votes[$seat]]
                if(!$participant -or $participant.leaveSeq -le $record.winSeq){throw "Participant missing before win in $session"}
                $participant.client=$names[$seat]
            }
            continue
        }
        $score=@($rows|Where-Object event -in 'objective.freeze','objective.thaw','score.deaths','score.frags','score.team','round.win')
        $uses=@($rows|Where-Object event -eq 'gear.use')
        $hits=@($rows|Where-Object event -eq 'impact.damage')
        # A two-seat freeze ends when the other side has no active player.
        # The freeze reports the victim's side and precedes UpdateFrozen,
        # which can award the point on the next server tick.
        if($isFreeze){
            $perPoint=if($Mode -eq 'FREEZE'){3}else{1}
            if(($score.event -join ',') -ne $expectedScore -or $hits.Count -ne $perPoint*$rules.goal -or
                $score[-1].actor -ne $record.winnerId -or $score[-1].value -ne $rules.goal -or $score[-2].ms -ne $record.winMs){
                throw "Unexpected $Mode series in $session"
            }
            $prior=0
            for($r=0;$r -lt $rules.goal;$r++){
                $freeze=$score[2*$r]
                $point=$score[2*$r+1]
                $last=($r+1)*$perPoint-1
                $damage=$hits[($r*$perPoint)..$last]
                if($freeze.actor -ne $record.victimId -or $freeze.value -ne $record.voterTeams[1-$index] -or
                   $freeze.ms -ne $hits[$last].ms -or $point.actor -ne $record.winnerId -or $point.value -ne $r+1 -or
                   ($damage|Where-Object {$_.actor -ne $record.victimId -or $_.ms -le 0 -or $_.seq -le $prior -or $_.seq -ge $freeze.seq})){
                    throw "Wrong damage or point attribution in $Mode round $($r+1) in $session"
                }
                $prior=$point.seq
            }
        }elseif(($score.event -join ',') -ne $expectedScore -or
            $score[0].actor -ne $record.victimId -or !$hits.Count -or $score[0].ms -ne $hits[-1].ms -or
            ($score[0].value -ne 1 -or $score[0].ms -ne $record.winMs) -or
            ($score|Select-Object -Skip 1|Where-Object {$_.actor -ne $record.winnerId -or $_.value -ne 1 -or $_.ms -ne $record.winMs}) -or
            ($hits|Where-Object {$_.actor -ne $record.victimId -or $_.value -le 0 -or $_.ms -le 0 -or $_.seq -ge $score[0].seq}) -or
            ($hits|Measure-Object value -Sum).Sum -ne 100){
            throw "Invalid server damage or one-point $Mode score sequence in $session"
        }
        if($Mode -in 'DM','TDM','CIRCUIT'){
            if($Mode -eq 'CIRCUIT'){
                # Walking the Foundry lane grants Wisp and Crown to opposite
                # seats. Neither pickup should replace the selected starter.
                $grants=@($rows|Where-Object event -eq 'pickup.gear')
                if([regex]::Matches($part,"ROOM action id=$($record.winnerId) pack=circuit kit=0\b").Count -ne 1 -or
                   (($grants.value|Sort-Object) -join ',') -ne '7,8' -or
                   (($grants.actor|Sort-Object) -join ',') -ne (($votes|Sort-Object) -join ',') -or
                   ($uses|Where-Object value -ne 0) -or $uses.Count -lt 3 -or
                   ($hits.value -join ',') -ne '19,19,19,19,19,5'){
                    throw "Expected lane pickups and Duet activations from the winner in $session"
                }
            }
            if(!$uses.Count -or $uses[0].seq -ge $hits[0].seq -or
                ($uses|Where-Object {$_.actor -ne $record.winnerId -or $_.ms -le 0 -or $_.seq -ge $score[0].seq})){
                throw "Invalid $Mode gear use in $session"
            }
        }else{
            # The fixed kits bypass the base inventory. The two instant
            # variants force the heavy action even for a primary click.
            $expectedHits=if($Mode -eq 'FREEZE'){'36,36,28'}else{'100'}
            if($isFreeze){$expectedHits=(@($expectedHits)*$rules.goal) -join ','}
            if($uses.Count -or 'pickup.gear' -in $rows.event -or ($hits.value -join ',') -ne $expectedHits){
                throw "Unexpected fixed kit or damage sequence in $session"
            }
            if($Mode -eq 'FREEZE' -and [regex]::Matches($part,"ROOM action id=$($record.winnerId) pack=freeze kit=0\b").Count -ne 1){
                throw "Missing Freeze primary action from the winner in $session"
            }
        }
        foreach($seat in 0,1){
            $participant=$roster[[string]$votes[$seat]]
            if(!$participant -or $participant.leaveSeq -le $score[-1].seq){throw "Participant missing before win in $session"}
            $participant.client=$names[$seat]
        }
        if($isTeam){
            # Votes identify the actual clients. Rematch travel can reverse
            # the join order, so resolve both sides afresh for each session.
            $sides=@($votes|ForEach-Object {$roster[[string]$_].team})
            if($sides[0] -eq $sides[1] -or ($sides -join ',') -ne ($record.voterTeams -join ',') -or
                $roster[[string]$score[-2].actor].team -ne $sides[$index]){
                throw "Ready voters or team score attribution changed in $session"
            }
            $record.winnerTeam=$sides[$index]
            $record.victimTeam=$sides[1-$index]
            $record.teamScore=$score[-2].value
            $record.teamScoreSeq=$score[-2].seq
            if($isFreeze){
                $record.freezeSeq=$score[-3].seq
                $record.freezeMs=$score[-3].ms
            }
        }
        $record.events=$rows.Count
        $record.winSeq=$score[-1].seq
        $record.frags=$roster[[string]$record.winnerId].frags
        $record.deaths=$roster[[string]$record.victimId].deaths
        $record.uses=$uses.Count
        $record.hits=$hits.Count
        $record.hitValues=@($hits.value)
        $record.damage=$roster[[string]$record.victimId].damageTaken
    }
}
