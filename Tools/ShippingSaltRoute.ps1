# TestShippingRoom helpers. Each Salt Run match spans two rounds within
# one server session. The next match gets fresh player IDs and team choices.
function Wait-ShippingSaltMarker($Proof,[int]$Number,[string]$Pattern,[int]$Seconds=32){
    $until=(Get-Date).AddSeconds($Seconds)
    do{
        Wait-ShippingStep $Proof 350
        $sessions=[regex]::Split((Read-ShippingServer),'ROOM dedicated rematch players=2')
        if($sessions.Count -ne $Number){throw "Unexpected travel during Salt Run match $Number"}
        $part=$sessions[-1]
        if($part -match 'cause=RosterLost|phase=RoundEnd cause=Timeout|Error: FLOW|FLOW rejected'){
            throw "Salt Run left normal play. $($Matches[0])"
        }
        $seen=[regex]::Matches($part,$Pattern)
        if($seen.Count -eq 1){return}
        if($seen.Count -gt 1){throw "Repeated Salt Run marker $Pattern"}
    }while((Get-Date) -lt $until)
    throw "Salt Run match $Number missing $Pattern"
}

function Send-ShippingSaltPurchase($Proof,$Client,[int]$Kit,[string]$Attempt=''){
    # Shop keys are 1-based. Index 3 selects armor on Salt Run 1.1.
    $key=49+$Kit
    $Proof.Report.keys+="$($Client.Name) buy $($Kit+1)$Attempt"
    $Client.UI.Key($key,$true)
    try{Start-Sleep -Milliseconds 160}finally{$Client.UI.Key($key,$false)}
}

function Move-ShippingSaltPair($Proof,$West,$East,[int]$WestKey,[int]$EastKey,[int]$Duration){
    $Proof.Report.keys+="$($West.Name) $([char]$WestKey) and $($East.Name) $([char]$EastKey) held $Duration ms"
    $West.UI.Key($WestKey,$true)
    try{
        $East.UI.Key($EastKey,$true)
        try{Start-Sleep -Milliseconds $Duration}finally{$East.UI.Key($EastKey,$false)}
    }finally{$West.UI.Key($WestKey,$false)}
    Wait-ShippingStep $Proof 480
}

function Invoke-ShippingSaltMatch($Proof,$Winner,$Other,[int]$Number,[int]$WinningSide,[int]$WinnerId,[int]$OtherId,[switch]$Armor){
    if($WinningSide -notin 0,1 -or $Number -notin 1,2 -or $WinnerId -eq $OtherId){throw 'Invalid Salt Run seats'}
    foreach($round in 1,2){
        $buy=3*$round-1
        $live=$buy+1
        $end=$live+1
        Wait-ShippingSaltMarker $Proof $Number "(?i)FLOW server phase=Buy cause=\w+ serial=$buy seconds=20\b"
        Wait-ShippingStep $Proof 550
        $opponentKit=3-$round
        if($Armor -and $round -eq 2){
            Send-ShippingSaltPurchase $Proof $Winner 0 ' (attempt to sell carried Wave)'
        }else{
            Send-ShippingSaltPurchase $Proof $Winner $round
        }
        Send-ShippingSaltPurchase $Proof $Other $opponentKit
        if(!$Armor -or $round -eq 1){
            Wait-ShippingSaltMarker $Proof $Number "SALT trade id=$WinnerId kit=$round credits=2\b" 8
        }
        Wait-ShippingSaltMarker $Proof $Number "SALT trade id=$OtherId kit=$opponentKit credits=0\b" 8
        if($Armor){
            if($round -eq 1){
                Send-ShippingSaltPurchase $Proof $Winner 3
                Wait-ShippingSaltMarker $Proof $Number "SALT armor id=$WinnerId armor=25 credits=0\b" 8
                Send-ShippingSaltPurchase $Proof $Winner 3 ' (repeat armor attempt)'
            }else{
                Send-ShippingSaltPurchase $Proof $Other 3 ' (armor attempt at zero credits)'
            }
        }
        Wait-ShippingSaltMarker $Proof $Number "(?i)FLOW server phase=Live cause=Timeout serial=$live seconds=80\b"
        Wait-ShippingStep $Proof 1350
        if($round -eq 1){
            # The starting sheds screen the players. Verify that the other
            # seat can use its purchase before they move into the same lane.
            $Proof.Report.keys+="$($Other.Name) primary at spawn"
            $Other.UI.Primary($true)
            try{Start-Sleep -Milliseconds 350}finally{$Other.UI.Primary($false)}
            Wait-ShippingSaltMarker $Proof $Number "ROOM action id=$OtherId pack=salt kit=2\b" 8
        }
        # Saltworks::Start places the attacking side in the west shed.
        # Live resets both pawns and facing. Align against the unobstructed
        # negative-Y boundary before turning into the lane with forward input.
        $west,$east=if($WinningSide -eq $round-1){$Winner,$Other}else{$Other,$Winner}
        Move-ShippingSaltPair $Proof $west $east 65 68 6000
        Move-ShippingSaltPair $Proof $west $east 87 87 5050
        $Proof.Report.keys+="$($Winner.Name) primary round $round"
        $Winner.UI.Primary($true)
        try{Wait-ShippingStep $Proof 1850}finally{$Winner.UI.Primary($false)}
        Wait-ShippingSaltMarker $Proof $Number "(?i)FLOW server phase=RoundEnd cause=RoundWon serial=$end seconds=4\b" 8
        Write-Host "Salt Run match $Number round $round won after Buy and live play"
    }
    Wait-ShippingSaltMarker $Proof $Number '(?i)FLOW server phase=Results cause=MatchWon serial=8 seconds=0\b' 8
}

# The frozen 1.1 server records successful transactions and side-swap
# balances. Denied inputs are observable only as keys and no extra debit.
function Confirm-ShippingSaltEconomy($Rows,$Record){
    $winner=$Record.winnerId
    $other=$Record.opponentId
    if('impact.armor' -in $Rows.event -or ($Rows|Where-Object {$_.event -like 'salt.*' -and $_.actor -notin $winner,$other})){
        throw 'Armor was consumed or a nonparticipant used the shop'
    }
    # Keep each player in server order. Awards can straddle score.team
    # because either player may be first in the roster after travel.
    $expectedWinner=@(
        'salt.credits=4','participant.spawn=4',
        'salt.kit=1','salt.credits=2','salt.armor=25','salt.credits=0','participant.spawn=5',
        'score.frags=1','salt.credits=4','score.team=1',
        'salt.retained=1','salt.credits=4','participant.spawn=6','participant.spawn=7',
        'score.frags=2','salt.credits=8','score.team=2'
    )
    $expectedOther=@(
        'salt.credits=4','participant.spawn=4',
        'salt.kit=2','salt.credits=0','participant.spawn=5',
        'score.deaths=1','salt.credits=2',
        'salt.credits=2','participant.spawn=6',
        'salt.kit=1','salt.credits=0','participant.spawn=7',
        'score.deaths=2','salt.credits=2'
    )
    foreach($id in $winner,$other){
        $expected=if($id -eq $winner){$expectedWinner}else{$expectedOther}
        $actual=@($Rows|Where-Object {
            $_.actor -eq $id -and ($_.event -like 'salt.*' -or $_.event -in 'score.frags','score.deaths','score.team' -or
                ($_.event -eq 'participant.spawn' -and $_.value -ge 4))
        }|ForEach-Object {"$($_.event)=$($_.value)"})
        if(($actual -join ',') -cne ($expected -join ',')){
            throw "Unexpected Salt Run 1.1 economy for actor $id. Observed $($actual -join ', ')"
        }
    }
    $Record.saltEconomy=[ordered]@{
        armorBought=($Rows|Where-Object event -eq 'salt.armor').value
        retainedKit=($Rows|Where-Object event -eq 'salt.retained').value
        winnerBalances=@($Rows|Where-Object {$_.actor -eq $winner -and $_.event -eq 'salt.credits'}|ForEach-Object value)
        opponentBalances=@($Rows|Where-Object {$_.actor -eq $other -and $_.event -eq 'salt.credits'}|ForEach-Object value)
        absorbed=0
    }
}

# Validate the closed stream and log independently of the input timeline.
function Confirm-ShippingSaltMatch($Rows,$Record,[string]$Part,[switch]$Armor){
    $winner=$Record.winnerId
    $other=$Record.opponentId
    $expected=@('Lobby cause=Start serial=1 seconds=0','Buy cause=StartGame serial=2 seconds=20',
        'Live cause=Timeout serial=3 seconds=80','RoundEnd cause=RoundWon serial=4 seconds=4',
        'Buy cause=Timeout serial=5 seconds=20','Live cause=Timeout serial=6 seconds=80',
        'RoundEnd cause=RoundWon serial=7 seconds=4','Results cause=MatchWon serial=8 seconds=0')
    $phases=[regex]::Matches($Part,'(?im)^\[([0-9.:-]+)\][^\r\n]*?FLOW server phase=(\w+ cause=\w+ serial=\d+ seconds=\d+)\b')
    $trades=if($Armor){3}else{4}
    if($phases.Count -ne $expected.Count -or [regex]::Matches($Part,'SALT trade id=').Count -ne $trades -or
       [regex]::Matches($Part,'SALT armor id=').Count -ne [int]$Armor.IsPresent -or
       [regex]::Matches($Part,'ROOM action id=').Count -ne 2){throw 'Incomplete Salt Run phases, shop trades or player actions'}
    $clock=for($i=0;$i -lt $phases.Count;++$i){
        if($phases[$i].Groups[2].Value -ne $expected[$i]){throw "Expected Salt Run $($expected[$i])"}
        [datetime]::ParseExact($phases[$i].Groups[1].Value,'yyyy.MM.dd-HH.mm.ss:fff',[CultureInfo]::InvariantCulture)
    }
    $pause=($clock[4]-$clock[3]).TotalMilliseconds
    if($pause -lt 3800 -or $pause -gt 6000 -or ($clock[7]-$clock[6]).TotalMilliseconds -notin 0..1500){
        throw 'Unexpected Salt Run side swap or results delay'
    }
    $firstLive=$Part.Substring($phases[2].Index,$phases[3].Index-$phases[2].Index)
    if($firstLive -notmatch "ROOM action id=$winner pack=salt kit=1\b" -or
       $firstLive -notmatch "ROOM action id=$other pack=salt kit=2\b"){throw 'Missing first live actions for the purchased kits'}

    $scores=@($Rows|Where-Object event -in 'score.deaths','score.frags','score.team','round.win')
    if(($scores.event -join ',') -ne 'score.deaths,score.frags,score.team,score.deaths,score.frags,score.team,round.win' -or
       ($scores.value -join ',') -ne '1,1,1,2,2,2,2' -or
       ($scores.actor -join ',') -ne "$other,$winner,$winner,$other,$winner,$winner,$winner" -or
       $scores[-1].ms -ne $Record.winMs -or $scores[-2].ms -ne $Record.winMs){throw 'Expected two Salt Run elimination points and one win'}
    $hits=@($Rows|Where-Object event -eq 'impact.damage')
    $signature=if($Armor){'44,44,12,44,44,12'}else{'44,44,12,30,30,30,10'}
    if(($hits.value -join ',') -ne $signature -or ($hits|Where-Object actor -ne $other)){
        throw "Expected two Salt Run eliminations of actor $other with damage $signature"
    }
    $spawns=@($Rows|Where-Object event -eq 'participant.spawn')
    foreach($id in $winner,$other){
        $lives=@($spawns|Where-Object actor -eq $id)
        if(($lives.value -join ',') -ne '1,2,3,4,5,6,7'){throw "Unexpected Salt Run spawn sequence for $id"}
    }
    if($Armor){Confirm-ShippingSaltEconomy $Rows $Record}
    elseif($Rows|Where-Object event -like 'salt.*'){throw 'Unexpected economy events on the 1.0 Salt Run route. Check the release pair and -Armor.'}
    $Record.saltPauseMs=$pause
    $Record.saltRounds=foreach($round in 1,2){
        $buy=1+3*($round-1)
        $duration=($clock[$buy+1]-$clock[$buy]).TotalMilliseconds
        $liveMs=($clock[$buy+2]-$clock[$buy+1]).TotalMilliseconds
        if($duration -lt 19800 -or $duration -gt 22000 -or $liveMs -lt 10000 -or $liveMs -ge 80000){
            throw "Invalid buy or live time in Salt Run round $round"
        }
        # Four initial credits each. Wave costs two and Prism four.
        # A win pays four and a loss pays two. Only 1.1 carries the kit.
        $shop=$Part.Substring($phases[$buy].Index,$phases[$buy+1].Index-$phases[$buy].Index)
        $opponentKit=3-$round
        $winnerKit=if($Armor){1}else{$round}
        $winnerCredits=if(!$Armor){2}elseif($round -eq 1){0}else{4}
        if($shop -notmatch "SALT trade id=$other kit=$opponentKit credits=0\b" -or
           ((!$Armor -or $round -eq 1) -and $shop -notmatch "SALT trade id=$winner kit=$winnerKit credits=2\b") -or
           ($Armor -and $round -eq 1 -and $shop -notmatch "SALT armor id=$winner armor=25 credits=0\b")){
            throw "Unexpected trade or balance in Salt Run round $round"
        }
        $live=@($spawns|Where-Object value -eq (3+2*$round))
        $damage=if($round -eq 1){$hits[0..2]}else{$hits[3..($hits.Count-1)]}
        $death=$scores[3*($round-1)]
        $point=$scores[3*$round-1]
        if($live.Count -ne 2 -or $live[0].ms -ne $live[1].ms -or $live[1].seq -ge $damage[0].seq -or
           $damage[-1].seq -ge $death.seq -or $damage[-1].ms -ne $death.ms -or
           $death.ms -ne $scores[3*$round-2].ms -or $point.ms -lt $death.ms -or $point.ms-$death.ms -gt 500 -or
           ($round -eq 2 -and $live[0].ms -le $scores[2].ms)){
            throw "Score and live spawns do not agree in Salt Run round $round"
        }
        [ordered]@{round=$round;attackingTeam=$round-1;winnerAttacking=($Record.winnerTeam -eq $round-1)
            buyMs=$duration;liveMs=$liveMs;winnerKit=$winnerKit;opponentKit=$opponentKit;winnerCredits=$winnerCredits;opponentCredits=0
            damage=($damage|Measure-Object value -Sum).Sum;liveStartMs=$live[0].ms;scoreMs=$point.ms;pointSeq=$point.seq}
    }
}
