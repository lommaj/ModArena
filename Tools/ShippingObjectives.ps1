# Specialized paths for TestShippingRoom. Use only the private desktop inputs
# accepted by ShippingWindow. Read score and team assignments from the server.
function Get-ShippingRules([string]$Mode,[string]$Arena){
    $rules=[ordered]@{playlist=$Mode;arena='Foundry';profile='Foundry';goal=1;bits=0;class='ArenaMode';special=$false}
    switch($Mode){
        CIRCUIT {
            $rules.playlist='DM';$rules.class='CircuitMode'
        }
        SURGE {
            $rules.playlist='DM';$rules.arena='Conduit';$rules.profile='Surge'
            $rules.bits=2;$rules.class='SurgeMode';$rules.goal=2;$rules.special=$true
        }
        SALTRUN {
            $rules.arena='Saltworks';$rules.class='SaltRunMode';$rules.goal=2;$rules.special=$true
        }
        RELAY {
            $rules.playlist='CTF';$rules.class='RelayMode';$rules.special=$true
            $rules.arena=if($Arena -eq 'Cableworks'){'Cableworks'}else{'Sunlock'}
        }
        CTF {$rules.special=$true}
        {$_ -in 'FREEZE','INSTAFREEZE'} {$rules.goal=3}
    }
    if($Arena -and $Arena -ne $rules.arena){throw "Invalid arena $Arena for $Mode"}
    # The game builds Conduit after the initial FRONT line. Check LOCATION
    # and every event against the finished geometry, including after travel.
    $initial=if($Mode -eq 'SURGE'){'Foundry'}else{$rules.arena}
    $rules.stage="FRONT stage=Room mode=$($rules.playlist) arena=$initial goal=$($rules.goal) bits=$($rules.bits)\b"
    $rules
}

function Get-ShippingEvents([string]$Container,[string]$Session){
    if($Session -cnotmatch '^[A-F0-9]{32}$'){throw 'Invalid stats ID'}
    $events=& wsl.exe -d ModArenaDocker -u root --exec docker exec $Container cat "/opt/shipping/ModArena/Saved/Stats/$Session.jsonl"
    if($LASTEXITCODE){throw 'Could not read server telemetry'}
    $events|Where-Object { $_.EndsWith('}') }|ConvertFrom-Json
}

function Get-ShippingSides($Rows,$Voters){
    foreach($id in $Voters){
        $join=@($Rows|Where-Object {$_.event -eq 'participant.join' -and $_.actor -eq $id})
        if($join.Count -ne 1 -or $join[0].value -notin 0,1){throw "No unique team assignment for voter $id"}
        $join[0].value
    }
}

function Invoke-ShippingObjective($Proof,$Players,[int]$Number,[string]$Mode,$Rules,$Voters,[string]$Session,[string]$Container,[switch]$Armor){
    $which=$Number-1
    $winner=$Players[$which]
    $other=$Players[1-$which]
    if($Mode -eq 'SURGE'){
        # Cross into the center scoring ring from either end of the lane.
        $Proof.Report.keys+="$($winner.Name) W held"
        $winner.UI.Key(87,$true)
        try{Start-Sleep -Milliseconds 1010}finally{$winner.UI.Key(87,$false)}
        Wait-ShippingStep $Proof 500
        $Proof.Report.keys+="$($winner.Name) primary held"
        $winner.UI.Primary($true)
        try{Wait-ShippingStep $Proof 3250}finally{$winner.UI.Primary($false)}
        return
    }
    $joins=@(Get-ShippingEvents $Container $Session)
    $sides=@(Get-ShippingSides $joins $Voters)
    if($sides[0] -eq $sides[1]){throw 'Expected opposing sides'}
    if($Mode -eq 'SALTRUN'){
        Invoke-ShippingSaltMatch $Proof $winner $other $Number $sides[$which] $Voters[$which] $Voters[1-$which] -Armor:$Armor
    }else{
        Invoke-ShippingFlagRoute $Proof $winner $other $Rules.arena $sides[$which]
    }
}

function Confirm-ShippingObjective($Rows,$Record,[string]$Mode,[string]$Part,[switch]$Armor){
    $wins=@($Rows|Where-Object event -eq 'round.win')
    $winner=$Record.winnerId
    $other=$Record.opponentId
    $score=@($Rows|Where-Object event -in 'score.deaths','score.frags','score.team','round.win')
    $hits=@($Rows|Where-Object event -eq 'impact.damage')
    if($wins.Count -ne 1 -or $wins[0].actor -ne $winner -or $wins[0].ms -ne $Record.winMs -or $Record.winMs -le 0){
        throw "Expected a single $Mode win by voter $winner"
    }
    $Record.winSeq=$wins[0].seq
    $Record.points=$wins[0].value
    $Record.events=$Rows.Count
    if($Mode -eq 'SURGE'){
        if(($score.event -join ',') -ne 'score.deaths,score.frags,round.win' -or
           ($score.value -join ',') -ne '1,3,3' -or ($score.actor -join ',') -ne "$other,$winner,$winner" -or
           ($score|Where-Object ms -ne $Record.winMs) -or !$hits.Count -or
           ($hits|Where-Object {$_.actor -ne $other -or $_.value -le 0 -or $_.seq -ge $score[0].seq}) -or
           ($hits|Measure-Object value -Sum).Sum -ne 100 -or $Part -notmatch "ROOM action id=$winner pack=surge kit=0\b"){
            throw 'Expected a three-point center score on Conduit'
        }
        return
    }
    $sides=@(Get-ShippingSides $Rows $Record.voters)
    if($sides[0] -eq $sides[1] -or ($sides -join ',') -ne ($Record.voterTeams -join ',')){throw 'Team assignment changed'}
    $Record.winnerTeam=($Rows|Where-Object {$_.event -eq 'participant.join' -and $_.actor -eq $winner}).value
    if($Mode -eq 'SALTRUN'){
        Confirm-ShippingSaltMatch $Rows $Record $Part -Armor:$Armor
        return
    }
    $flags=@($Rows|Where-Object {$_.event -like 'objective.*' -or $_.event -like 'score.*' -or $_.event -eq 'round.win'})
    $enemy=1-$Record.winnerTeam
    if(($flags.event -join ',') -ne 'objective.take,objective.capture,score.team,round.win' -or
       ($flags.actor|Where-Object {$_ -ne $winner}) -or ($flags.value -join ',') -ne "$enemy,$enemy,1,1" -or
       $flags[0].ms -le 0 -or $flags[0].ms -ge $flags[1].ms -or
       ($flags|Select-Object -Skip 1|Where-Object ms -ne $Record.winMs)){
        throw "Expected voter $winner to take the enemy flag and return it to score"
    }
    $Record.takeMs=$flags[0].ms
    $Record.carryMs=$Record.winMs-$Record.takeMs
}
