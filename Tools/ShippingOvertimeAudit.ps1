# Offline replay of the seven-round Shipping Salt Run proof. Read only flushed
# server artifacts and the driver's observations. Recompute all derived fields.
function Confirm-ShippingOvertime($Report,[string]$Dir){
    $names='First','Second'
    $clients=$Report.observations
    if($Report.mode -ne 'SALTRUN' -or $Report.arena -ne 'Saltworks' -or !$Report.armor -or
       $Report.rounds.Count -ne 1 -or $clients.Count -ne 2 -or ($clients.client -join ',') -cne 'First,Second' -or
       $clients[0].pid -eq $clients[1].pid -or $clients[0].hwnd -eq $clients[1].hwnd -or
       $clients[0].playPort -eq $clients[1].playPort){throw 'Expected one Saltworks series with two distinct clients'}
    $record=$Report.rounds[0]
    $voters=$record.voters
    if($voters.Count -ne 2 -or $voters[0] -eq $voters[1] -or ($Report.voters -join ',') -ne ($voters -join ',') -or
       $record.winner -cne 'First' -or $record.winnerId -ne $voters[0] -or $record.opponentId -ne $voters[1] -or
       $record.voterTeams.Count -ne 2 -or $record.winnerTeam -ne $record.voterTeams[0] -or
       $record.ports.Count -ne 2 -or $record.ports[0] -eq $record.ports[1]){throw 'Unexpected overtime voters or winner'}
    foreach($i in 0,1){
        $client=$clients[$i]
        if(!$client.normalExit -or $client.samples -lt 5 -or $client.pid -le 0 -or $client.hwnd -eq 0 -or
           "UDP 127.0.0.1 $($record.ports[$i])" -notin $client.sockets -or
           "UDP 127.0.0.1 $($client.playPort)" -notin $client.sockets){
            throw "Missing both lobby sockets or clean exit for $($names[$i])"
        }
    }
    $expectedKeys=@('First J','First Enter','Second J','Second Enter','First Enter','Second Enter','First buy 4','Second buy 4')
    foreach($r in 1..7){
        $side=($r-1)%2
        $west,$east=if($record.voterTeams[0] -eq $side){$names}else{$names[1],$names[0]}
        $expectedKeys+="$west A and $east D held 6000 ms","$west W and $east W held 5050 ms","$($names[$side]) primary round $r"
    }
    foreach($name in $names){$expectedKeys+="$name Escape","$name Up","$name Enter (quit)"}
    if(($Report['keys'] -join '|') -cne ($expectedKeys -join '|')){throw 'Unexpected join, vote, purchase, round inputs or exit order'}

    $path="$Dir\Server.log"
    $log=Get-Content -LiteralPath $path -Raw
    $parts=[regex]::Split($log,'STATS session=')
    $files=@(Get-ChildItem -LiteralPath "$Dir\Server.stats" -File -Filter '*.jsonl')
    if($parts.Count -ne 3 -or $files.Count -ne 2 -or
       $log -match 'Fatal error|Ensure condition failed|Error: (ROOM|SESSION)|Actor channel failed|PreLogin failure:|ROOM dedicated countdown canceled|SALT trade|SALT seat (reserved|restored|rejected|expired)'){
        throw 'Expected two clean Salt server sessions, no replacement seats or kit trades'
    }
    foreach($marker in "Game class is 'SaltRunMode'",'LOCATION Saltworks practice=0\b','FRONT stage=Room mode=SALTRUN arena=Saltworks goal=3 bits=0\b'){
        if([regex]::Matches($log,$marker).Count -ne 2){throw "Missing repeated room configuration $marker"}
    }
    $server=[ordered]@{logSha256=(Get-FileHash -LiteralPath $path).Hash;mode='SALTRUN';arena='Saltworks';goal=3
        joins=0;denials=0;events=0;sessions=@()}
    $facts=@()

    function Confirm-SaltRow([string]$Event,[int]$Actor,[int]$Value){
        $row=$rows[$cursor.index]
        if(!$row -or $row.event -cne $Event -or $row.actor -ne $Actor -or $row.value -ne $Value){
            throw "Session $session event $($cursor.index+1) expected $Event $Actor $Value, got $($row.event) $($row.actor) $($row.value)"
        }
        $cursor.index++
    }
    function Get-SaltStamp($Marker){
        [datetime]::ParseExact($Marker.Groups[1].Value,'yyyy.MM.dd-HH.mm.ss:fff',[CultureInfo]::InvariantCulture)
    }
    function Get-SaltMarker([string]$Tag){
        $hits=[regex]::Matches($part,"(?m)^\[([0-9.:-]+)\].*$Tag\b")
        if($hits.Count -ne 1){throw "Expected exactly one $Tag"}
        $hits[0]
    }
    foreach($room in 1,2){
        $part=$parts[$room]
        if($part -notmatch '^([0-9a-fA-F]{32})\b'){throw 'Missing session ID'}
        $session=$Matches[1]
        $file=@($files|Where-Object BaseName -ceq $session)
        if($file.Count -ne 1 -or (($session -ceq $record.session) -ne ($room -eq 1))){throw "Unexpected stream $session"}
        $rows=@(Get-Content -LiteralPath $file[0].FullName | ConvertFrom-Json)
        $footer=[regex]::Matches($part,'STATS finished events=(\d+) dropped=(\d+)\b')
        if($footer.Count -ne 1 -or $rows.Count -ne [int]$footer[0].Groups[1].Value -or $footer[0].Groups[2].Value -ne '0'){
            throw "Missing events or incomplete shutdown in $session"
        }
        $ms=0;$seq=0
        foreach($row in $rows){
            $seq++
            if($row.version -ne 1 -or $row.session -cne $session -or $row.map -cne 'Saltworks' -or $row.profile -cne 'FOUNDRY' -or
               $row.seq -ne $seq -or $row.ms -lt $ms){throw "Inconsistent stream metadata at event $seq of $session"}
            $ms=$row.ms
        }
        # UE connection IDs are stable across travel. Compare privately, never
        # include machine names or raw login options in the condensed proof.
        $logins=@([regex]::Matches($part,'LogNet: Login request[^\r\n]*? userId: ([^\s,]+)')|ForEach-Object {$_.Groups[1].Value})
        $closes=@([regex]::Matches($part,'LogNet: UNetConnection::Close:[^\r\n]*?UniqueId: ([^\s,]+)')|ForEach-Object {$_.Groups[1].Value})
        if($room -eq 1){$original=$logins}
        if($logins.Count -ne 2 -or $logins[0] -eq $logins[1] -or $closes.Count -ne 2 -or
           ($logins|Where-Object {$_ -notin $original -or $_ -notin $closes}) -or
           [regex]::Matches($part,'LogNet: Join succeeded:').Count -ne 2 -or
           [regex]::Matches($part,'SESSION joined slot=0 players=1\b').Count -ne 1 -or
           [regex]::Matches($part,'SESSION joined slot=1 players=2\b').Count -ne 1){throw "Two-player connection mismatch in $session"}
        $joins=@($rows|Where-Object event -eq 'participant.join')
        $leaves=@($rows|Where-Object event -eq 'participant.leave')
        if($joins.Count -ne 2 -or $leaves.Count -ne 2 -or $joins[0].actor -eq $joins[1].actor -or
           ($joins|Where-Object {$_.ms -ne 0 -or $_.actor -lt 0}) -or
           (($joins.value|Sort-Object) -join ',') -ne '0,1' -or
           (($leaves.actor|Sort-Object) -join ',') -ne (($joins.actor|Sort-Object) -join ',')){
            throw "Roster mismatch in $session"
        }
        # First and Second enter separately in the initial lobby. The travel
        # order can change. In the final room they leave individually in order.
        if($room -eq 1){
            $actors=@($joins.actor)
            if(($actors -join ',') -ne ($voters -join ',') -or ($joins.value -join ',') -ne ($record.voterTeams -join ',')){
                throw 'Reported voters or sides differ from server participants'
            }
        }else{
            # Login and join can interleave in the new lobby. Each Escape is
            # followed by a confirmed server close before the next Escape.
            $actors=@($leaves.actor)
            if(($closes -join ',') -ne ($original -join ',')){throw 'Clients did not exit in input order'}
        }
        $cursor=@{index=0}
        Confirm-SaltRow round.open -1 0
        Confirm-SaltRow mod.active -1 3
        Confirm-SaltRow rules.switches -1 0
        foreach($join in $joins){
            Confirm-SaltRow participant.join $join.actor $join.value
            Confirm-SaltRow participant.spawn $join.actor 1
        }
        if($room -eq 2){
            if($ms -ne 0 -or $part -match 'ROOM dedicated (ready|countdown|rematch)|ROOM action|FRONT live|FLOW server|SALT armor'){
                throw 'Series state, readiness or actions leaked across travel'
            }
            $Report.finalRoom=$session
        }else{
            $ready=[regex]::Matches($part,'ROOM dedicated ready id=(\d+) value=(\d+)\b')
            $countdown=Get-SaltMarker 'ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1'
            $start=Get-SaltMarker 'FRONT live SALTRUN players=2 opponents=0'
            $travel=Get-SaltMarker 'ROOM dedicated rematch players=2'
            if($ready.Count -ne 2 -or $ready[1].Index -ge $countdown.Index -or
               [regex]::Matches($part,'ROOM dedicated (ready|countdown|rematch)\b').Count -ne 4 -or
               [regex]::Matches($part,'SALT armor ').Count -ne 2 -or [regex]::Matches($part,'ROOM action ').Count -ne 2){
                throw 'Expected two explicit votes, two armor purchases and both primary activations'
            }
            $flow=[regex]::Matches($part,'(?m)^\[([0-9.:-]+)\].*FLOW server phase=(\w+ cause=\w+ serial=\d+ seconds=\d+)\b')
            $expected=@('Lobby cause=Start serial=1 seconds=0')
            foreach($r in 1..7){
                $cause=if($r -eq 1){'StartGame'}else{'Timeout'}
                $expected+="Buy cause=$cause serial=$(3*$r-1) seconds=20","Live cause=Timeout serial=$(3*$r) seconds=80","RoundEnd cause=RoundWon serial=$(3*$r+1) seconds=4"
            }
            $expected+='Results cause=MatchWon serial=23 seconds=0'
            if($flow.Count -ne $expected.Count){throw 'Unexpected series phase count'}
            for($i=0;$i -lt $flow.Count;$i++){
                if($flow[$i].Groups[2].Value -ne $expected[$i]){throw "Expected phase $($expected[$i])"}
            }
            $record.countdownMs=((Get-SaltStamp $start)-(Get-SaltStamp $countdown)).TotalMilliseconds
            $record.resultsMs=((Get-SaltStamp $travel)-(Get-SaltStamp $flow[-1])).TotalMilliseconds
            if($record.countdownMs -lt 2600 -or $record.countdownMs -gt 4000 -or $record.resultsMs -lt 14500 -or $record.resultsMs -gt 18000){
                throw 'Unexpected countdown or results duration'
            }
            foreach($i in 0,1){
                $id=$actors[$i]
                $purchase=Get-SaltMarker "SALT armor id=$id armor=25 credits=2"
                $action=Get-SaltMarker "ROOM action id=$id pack=salt kit=0"
                if($ready[$i].Groups[1].Value -ne "$id" -or $ready[$i].Groups[2].Value -ne '1' -or
                   $purchase.Index -le $flow[1].Index -or $purchase.Index -ge $flow[2].Index -or
                   $action.Index -le $flow[2+3*$i].Index -or $action.Index -ge $flow[3+3*$i].Index){
                    throw "Wrong vote, armor or first action for $($names[$i])"
                }
            }
            foreach($life in 2,3){foreach($id in $actors){Confirm-SaltRow participant.spawn $id $life}}
            $balances=@(4,4)
            foreach($r in 1..7){
                $side=($r-1)%2
                $winner=$actors[$side];$loser=$actors[1-$side]
                $tally=[int][math]::Ceiling($r/2)
                $buy=Get-SaltStamp $flow[3*$r-2]
                $live=Get-SaltStamp $flow[3*$r-1]
                $end=Get-SaltStamp $flow[3*$r]
                $pause=((Get-SaltStamp $flow[3*$r+1])-$end).TotalMilliseconds
                if(($live-$buy).TotalMilliseconds -lt 19800 -or ($live-$buy).TotalMilliseconds -gt 22000 -or
                   ($end-$live).TotalSeconds -lt 10 -or ($end-$live).TotalSeconds -ge 80 -or
                   ($r -lt 7 -and ($pause -lt 3800 -or $pause -gt 6000)) -or ($r -eq 7 -and ($pause -lt 0 -or $pause -gt 1500))){
                    throw "Invalid buy, live or swap timing in round $r"
                }
                foreach($i in 0,1){
                    Confirm-SaltRow salt.credits $actors[$i] $balances[$i]
                    Confirm-SaltRow participant.spawn $actors[$i] (2*$r+2)
                }
                if($r -eq 1){
                    foreach($i in 0,1){
                        Confirm-SaltRow salt.armor $actors[$i] 25
                        Confirm-SaltRow salt.credits $actors[$i] 2
                        $balances[$i]=2
                    }
                }
                foreach($id in $actors){Confirm-SaltRow participant.spawn $id (2*$r+3)}
                # Spark spends no ammo. Current Salt emits impact events only.
                # Accept multiple use events within that player's live volley.
                $remaining=100;$armor=if($r -le 2){25}else{0}
                while($remaining -gt 0){
                    while($rows[$cursor.index].event -eq 'gear.use'){Confirm-SaltRow gear.use $winner 0}
                    if($armor){Confirm-SaltRow impact.armor $loser $armor}
                    $damage=[math]::Min(28-$armor,$remaining)
                    Confirm-SaltRow impact.damage $loser $damage
                    $remaining-=$damage;$armor=0
                }
                Confirm-SaltRow score.deaths $loser $tally
                Confirm-SaltRow score.frags $winner $tally
                foreach($i in 0,1){
                    $award=if($i -eq $side){4}else{2}
                    $balances[$i]=[math]::Min(10,$balances[$i]+$award)
                    Confirm-SaltRow salt.credits $actors[$i] $balances[$i]
                    if($i -eq $side){
                        Confirm-SaltRow score.team $winner $tally
                        $score=$rows[$cursor.index-1]
                        if($r -eq 4){Confirm-SaltRow salt.overtime $winner 4}
                        if($r -eq 6){Confirm-SaltRow salt.decider $winner 7}
                        if($r -eq 7){
                            Confirm-SaltRow round.win $winner 4
                            $record.winSeq=$cursor.index
                            if($score.ms -ne $record.winMs -or $rows[$cursor.index-1].ms -ne $record.winMs){throw 'Win time mismatch'}
                        }
                    }
                }
                $facts+=[ordered]@{round=$r;winner=$names[$side];actor=$winner;attackingTeam=$side;scoreSeq=$score.seq;scoreMs=$score.ms
                    score="$tally-$([int][math]::Floor($r/2))";credits=@($balances);buyMs=($live-$buy).TotalMilliseconds;liveMs=($end-$live).TotalMilliseconds;pauseMs=$pause}
            }
        }
        foreach($leave in $leaves){Confirm-SaltRow participant.leave $leave.actor 0}
        Confirm-SaltRow round.close -1 0
        if($cursor.index -ne $rows.Count){throw "Extra events in $session"}
        $participants=@(foreach($i in 0,1){
            $id=$actors[$i]
            $join=$joins|Where-Object actor -eq $id
            $leave=$leaves|Where-Object actor -eq $id
            $events=@($rows|Where-Object actor -eq $id)
            $damageTaken=0
            foreach($entry in $events){if($entry.event -eq 'impact.damage'){$damageTaken+=[int]$entry.value}}
            [ordered]@{client=$names[$i];actor=$id;team=$join.value;joinSeq=$join.seq;leaveSeq=$leave.seq
                spawns=@($events|Where-Object event -eq 'participant.spawn').Count
                uses=@($events|Where-Object event -eq 'gear.use').Count
                damageTaken=$damageTaken
                frags=@($events|Where-Object event -eq 'score.frags').Count
                deaths=@($events|Where-Object event -eq 'score.deaths').Count}
        })
        $server.sessions+=[ordered]@{session=$session;sequence=$room;map='Saltworks';profile='FOUNDRY';streamSha256=(Get-FileHash -LiteralPath $file[0].FullName).Hash
            joins=2;participants=$participants;timeline=@($rows|Select-Object seq,ms,event,actor,value)}
        $server.joins+=$joins.Count
        $server.events+=$rows.Count
    }
    $Report.server=$server
    $Report.actorChannelFailures=0
    $Report.overtime=[ordered]@{score='4-3';goal=4;rounds=$facts}
}
