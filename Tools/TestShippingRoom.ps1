#requires -Version 7.4
# Two room seats and an optional replacement, each on a private inactive desktop.
# Server evidence comes from the matching local Docker image, with no
# gameplay test commands, menu bypass or client-side state manipulation.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [switch]$InstallPair,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Snapshot,
    [Parameter(Mandatory)][ValidatePattern('^Archive[a-zA-Z0-9_-]+$')][string]$ArchiveName,
    [ValidatePattern('^(?-i:qa-[a-z0-9][a-z0-9-]{0,40})\z')][string]$ImageTag='qa-shipping',
    [switch]$Replacement,
    [ValidateSet('DM','TDM')][string]$Mode='DM'
)
$ErrorActionPreference='Stop'
$Mode=$Mode.ToUpperInvariant()
. "$PSScriptRoot\ShippingWindow.ps1"
$PackageRoot=(Resolve-Path -LiteralPath $PackageRoot).Path
if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'Loopback UDP 7777 is occupied'}
if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777){throw 'A Shipping QA container is already present'}
$proof=New-ShippingProof $PackageRoot Room -InstallPair:$InstallPair
$proof.Report.snapshot=$Snapshot
$proof.Report.archive=$ArchiveName
$proof.Report.image="modarena-server:$ImageTag"
$proof.Report.mode=$Mode
$container="modarena-local-7777-$ImageTag"
$stopFile="$($proof.Dir)\stop.txt"
$serverLog="$($proof.Dir)\Server.log"
$job=$null
$fullReason='Arena full. Choose another host or wait for a free slot.'
$denial=[regex]::Escape("LogNet: PreLogin failure: $fullReason")
$extra=[int]$Replacement.IsPresent

function Assert-ShippingDenials([string]$Text,[switch]$Final){
    $errors=[regex]::Matches($Text,'PreLogin failure:').Count
    $full=[regex]::Matches($Text,$denial).Count
    if($errors -ne $full -or $errors -gt $extra -or ($Final -and $full -ne $extra)){
        throw 'Unexpected server denial or missing capacity rejection'
    }
}

function Read-ShippingServer {
    if($job.State -ne 'Running'){throw "Server job ended during play ($($job.State))"}
    $rows=& wsl.exe -d ModArenaDocker -u root --exec docker logs $container 2>&1
    if($LASTEXITCODE){throw 'Could not read the QA server log'}
    $text=$rows -join "`n"
    Assert-ShippingDenials $text
    if($text -match 'Fatal error|Ensure condition failed|Error: (ROOM|SESSION)|ROOM dedicated countdown canceled'){
        throw 'Unexpected server failure or countdown interruption'
    }
    $text
}

function Wait-ShippingServer([string]$Pattern,[int]$Count=1){
    $until=(Get-Date).AddSeconds(38)
    do{
        Wait-ShippingStep $proof 320
        $text=Read-ShippingServer
        $observed=[regex]::Matches($text,$Pattern).Count
        if((Get-Date) -gt $until -or $observed -gt $Count){throw "Expected $Count x $Pattern, got $observed"}
    }until($observed -eq $Count)
    Write-Host "Confirmed $Count x $Pattern"
    $text
}

function Assert-ShippingLink($Client,[bool]$Connected){
    if(!$Client.UI.Find()){throw 'UE window closed unexpectedly'}
    $sockets=@(Get-NetUDPEndpoint |Where-Object OwningProcess -eq $Client.UI.Game.Id)
    if($Connected){
        if($sockets.Count -ne 1 -or $sockets[0].LocalAddress -ne '127.0.0.1'){throw "$($Client.Name) expected one loopback game socket"}
        $Client.Report.playPort=$sockets[0].LocalPort
    }elseif($sockets.Count){throw "$($Client.Name) socket remained after return"}
}

# Check the final, flushed server streams independently of the mid-game
# samples. Keep this function read-only on disk so saved runs can be replayed.
function Confirm-ShippingHistory($Report,[string]$Directory,[string]$ImageTag,[string]$Mode='DM'){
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
    $isTeam=$Mode -eq 'TDM'
    $expectedScore=if($isTeam){'score.deaths,score.frags,score.team,round.win'}else{'score.deaths,score.frags,round.win'}
    if($Report.rounds.Count -ne 2 -or $sessions.Count -ne 4 -or $files.Count -ne 3 -or
        [regex]::Matches($final,"FRONT stage=Room mode=$Mode arena=Foundry goal=1 bits=0\b").Count -ne 3){
        throw "Expected two Foundry $Mode matches and a fresh two-seat waiting room"
    }
    $server=[ordered]@{logSha256=(Get-FileHash -LiteralPath $log).Hash;mode=$Mode;goal=1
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
            $rows[1].event -ne 'mod.active' -or $rows[1].value -ne 1 -or
            $rows[2].event -ne 'rules.switches' -or $rows[2].value -ne 0){
            throw "Incomplete or unexpected server stream for $session"
        }
        $roster=[ordered]@{}
        $seq=0
        $ms=0
        foreach($entry in $rows){
            if($entry.version -ne 1 -or $entry.session -cne $session -or $entry.seq -ne (++$seq) -or
                $entry.ms -lt $ms -or $entry.map -cne 'Foundry' -or $entry.profile -cne 'FOUNDRY'){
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
            if($ms -ne 0 -or $part -match 'ROOM dedicated (ready|countdown|rematch)|FRONT live' -or
                ($rows|Where-Object event -notin 'round.open','mod.active','rules.switches','participant.join','participant.spawn','participant.leave','round.close')){
                throw 'Unexpected gameplay in the fresh room'
            }
            $Report.finalRoom=$session
            continue
        }
        $record=$Report.rounds[$index]
        $votes=@([regex]::Matches($part,'ROOM dedicated ready id=(\d+) value=1')|ForEach-Object {[int]$_.Groups[1].Value})
        if($record.session -cne $session -or $votes.Count -ne 2 -or $votes[0] -eq $votes[1] -or
            ($votes -join ',') -ne ($record.voters -join ',') -or $record.winner -ne $names[$index] -or
            $record.winnerId -ne $votes[$index] -or $record.victimId -ne $votes[1-$index]){
            throw "Server vote order or winner changed for $session"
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
        $score=@($rows|Where-Object event -in 'score.deaths','score.frags','score.team','round.win')
        $uses=@($rows|Where-Object event -eq 'gear.use')
        $hits=@($rows|Where-Object event -eq 'impact.damage')
        if(($score.event -join ',') -ne $expectedScore -or
            $score[0].actor -ne $record.victimId -or ($score|Select-Object -Skip 1|Where-Object actor -ne $record.winnerId) -or
            ($score|Where-Object {$_.value -ne 1 -or $_.ms -ne $record.winMs}) -or
            !$uses.Count -or !$hits.Count -or $uses[0].seq -ge $hits[0].seq -or
            ($uses|Where-Object {$_.actor -ne $record.winnerId -or $_.ms -le 0 -or $_.seq -ge $score[0].seq}) -or
            ($hits|Where-Object {$_.actor -ne $record.victimId -or $_.value -le 0 -or $_.seq -ge $score[0].seq}) -or
            ($hits|Measure-Object value -Sum).Sum -ne 100){
            throw "Invalid server use, damage or one-point score sequence in $session"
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
                $roster[[string]$score[2].actor].team -ne $sides[$index]){
                throw "Ready voters or team score attribution changed in $session"
            }
            $record.winnerTeam=$sides[$index]
            $record.victimTeam=$sides[1-$index]
            $record.teamScore=$score[2].value
            $record.teamScoreSeq=$score[2].seq
        }
        $record.events=$rows.Count
        $record.winSeq=$score[-1].seq
        $record.frags=$score[1].value
        $record.deaths=$score[0].value
        $record.uses=$uses.Count
        $record.hits=$hits.Count
        $record.damage=$roster[[string]$record.victimId].damageTaken
    }
}

try{
    $job=Start-ThreadJob -ArgumentList $PSScriptRoot,$PackageRoot,$Snapshot,$ArchiveName,$stopFile,$serverLog,$ImageTag,$Mode -ScriptBlock {
        param($tools,$package,$snapshot,$archive,$stop,$server,$ImageTag,$Mode)
        $ErrorActionPreference='Stop'
        & "$tools\DockerArena.ps1" -Step Play -Port 7777 -Mode $Mode -Arena Foundry -Goal 1 -Profile Foundry -Snapshot $snapshot -ArchiveName $archive -PackageRoot $package -ImageTag $ImageTag -StopFile $stop -ServerLog $server
    }
    try{
        $until=(Get-Date).AddSeconds(100)
        while(!($job.Output -match 'Windows UDP 127\.0\.0\.1:7777 to ModArenaDocker 127\.0\.0\.1:7777')){
            if($job.State -notin 'Running','NotStarted' -or (Get-Date) -gt $until){throw 'Loopback server did not start'}
            Start-Sleep -Milliseconds 400
        }
        Write-Host 'Loopback server ready'
        $one=Start-ShippingClient $proof First
        $two=Start-ShippingClient $proof Second
        Assert-ShippingLink $one $false
        Assert-ShippingLink $two $false
        foreach($client in $proof.Clients){
            Send-ShippingKeys $proof $client J,Enter
            $joined=if($client.Name -eq 'First'){1}else{2}
            $null=Wait-ShippingServer 'LogNet: Join succeeded:' $joined
            Wait-ShippingStep $proof 1400
            Assert-ShippingLink $client $true
        }
        if($one.Report.playPort -eq $two.Report.playPort){throw 'Expected different client ports'}
        if($Replacement){
            # Test capacity before opening the first vote. The same rejected
            # process has to recover its setup screen and take the freed seat.
            $third=Start-ShippingClient $proof Third
            Assert-ShippingLink $third $false
            $retryPid=$third.UI.Game.Id
            $retryWindow=$third.UI.Window
            Send-ShippingKeys $proof $third J,Enter
            $denied=Wait-ShippingServer $denial
            if([regex]::Matches($denied,'LogNet: Join succeeded:').Count -ne 2 -or
               $denied -match 'ROOM dedicated ready|ROOM dedicated countdown|FRONT live'){
                throw 'The third guest was not rejected in the two-seat waiting room'
            }
            $null=Wait-ShippingServer 'UNetConnection::Close:' 1
            Wait-ShippingStep $proof 3200
            Assert-ShippingLink $third $false
            Assert-ShippingLink $one $true
            Assert-ShippingLink $two $true
            $firstPort=$one.Report.playPort
            Send-ShippingKeys $proof $two Escape
            $null=Wait-ShippingServer 'UNetConnection::Close:' 2
            Wait-ShippingStep $proof 1800
            Assert-ShippingLink $two $false
            Exit-ShippingSetup $proof $two
            if($third.UI.Game.Id -ne $retryPid -or $third.UI.Window -ne $retryWindow){
                throw 'The rejected guest was restarted before retry'
            }
            $prior=Read-ShippingServer
            if([regex]::Matches($prior,'LogNet: Join succeeded:').Count -ne 2){
                throw 'Unexpected automatic admission before retry'
            }
            Send-ShippingKeys $proof $third J,Enter
            $admitted=Wait-ShippingServer 'LogNet: Join succeeded:' 3
            Wait-ShippingStep $proof 1400
            Assert-ShippingLink $one $true
            Assert-ShippingLink $third $true
            if($one.Report.playPort -ne $firstPort -or $third.Report.playPort -eq $firstPort -or
               [regex]::Matches($admitted,'SESSION joined slot=1 players=2').Count -ne 2){
                throw 'Replacement did not recover the vacant seat beside the original guest'
            }
            if(Get-ChildItem -LiteralPath $two.Dir -Recurse -File -Filter '*.jsonl'){throw 'Unexpected solo match after departure'}
            $proof.Report.replacement=[ordered]@{denied=$fullReason;retryPid=$retryPid;retryWindow=$retryWindow.ToInt64()
                firstPort=$firstPort;replacementPort=$third.Report.playPort}
            $two=$third
            Write-Host 'Third guest was refused at capacity, recovered and joined through the same game window after Second quit.'
        }
        $players=@($one,$two)
        $proof.Report.rounds=@()
        $priorCloses=0
        $countdown='ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1'
        $running="FRONT live $Mode players=2 opponents=0"
        $travel='ROOM dedicated rematch players=2'
        foreach($number in 1,2){
            $winner=$players[$number-1]
            # The first input belongs to First even if the server assigns
            # different join slots after travel. Compare the votes by order.
            $initial=(Read-ShippingServer) -split $travel|Select-Object -Last 1
            if($initial -match 'ROOM dedicated ready|ROOM dedicated countdown|FRONT live'){throw 'Unexpected automatic start'}
            Send-ShippingKeys $proof $one Enter
            $null=Wait-ShippingServer 'ROOM dedicated ready id=\d+ value=1' (2*$number-1)
            Wait-ShippingStep $proof 3500
            $waiting=(Read-ShippingServer) -split $travel|Select-Object -Last 1
            if($waiting -match 'ROOM dedicated countdown|FRONT live'){throw 'One ready vote started the game'}
            Send-ShippingKeys $proof $two Enter
            $round=(Wait-ShippingServer $countdown $number) -split $travel|Select-Object -Last 1
            $votes=[regex]::Matches($round,'ROOM dedicated ready id=(\d+) value=1')
            if($votes.Count -ne 2 -or $votes[0].Groups[1].Value -eq $votes[1].Groups[1].Value){throw 'Two different players must vote'}
            $voters=@($votes|ForEach-Object {[int]$_.Groups[1].Value})
            $live=(Wait-ShippingServer $running $number) -split $travel|Select-Object -Last 1
            if($live -notmatch 'STATS session=([0-9a-fA-F]{32})'){throw 'No stats session supplied by the authoritative server'}
            $session=$Matches[1]
            if($proof.Report.rounds|Where-Object {$_.session -eq $session}){throw 'Server reused the prior session'}
            Wait-ShippingStep $proof 1500
            foreach($client in $players){Assert-ShippingLink $client $true}

            # Both Foundry modes start on opposite sides of the center lane.
            # Use only normal inputs. The other player scores the rematch.
            foreach($client in $players){
                $client.UI.Key(87,$true)
                $proof.Report.keys+="$($client.Name) W held"
            }
            try{Start-Sleep -Milliseconds 635}
            finally{foreach($client in $players){$client.UI.Key(87,$false)}}
            Wait-ShippingStep $proof 400
            $proof.Report.keys+="$($winner.Name) primary held"
            $winner.UI.Primary($true)
            try{Wait-ShippingStep $proof 3600}
            finally{$winner.UI.Primary($false)}

            $events=& wsl.exe -d ModArenaDocker -u root --exec docker exec $container cat "/opt/shipping/ModArena/Saved/Stats/$session.jsonl"
            if($LASTEXITCODE){throw 'Could not read server telemetry'}
            $data=@($events|Where-Object { $_.EndsWith('}') }|ConvertFrom-Json)
            $win=@($data|Where-Object event -eq round.win)
            $frags=@($data|Where-Object event -eq score.frags)
            $deaths=@($data|Where-Object event -eq score.deaths)
            if($win.Count -ne 1 -or $frags.Count -ne 1 -or $deaths.Count -ne 1 -or
               $win[0].actor -ne $voters[$number-1] -or $win[0].value -ne 1 -or $win[0].ms -le 0 -or
               $frags[0].actor -ne $win[0].actor -or $frags[0].value -ne 1 -or
               $deaths[0].actor -ne $voters[2-$number] -or $deaths[0].value -ne 1 -or
               $data[0].map -ne 'Foundry' -or $data[0].profile -ne 'FOUNDRY' -or
               'gear.use' -notin $data.event -or 'impact.damage' -notin $data.event){throw "Unexpected one-point match result in round $number"}
            $record=[ordered]@{session=$session;voters=$voters;winner=$winner.Name;winnerId=$win[0].actor
                victimId=$deaths[0].actor;winMs=$win[0].ms;ports=@($one.Report.playPort,$two.Report.playPort)}
            if($Mode -eq 'TDM'){
                $record.voterTeams=@(foreach($id in $voters){
                    $join=@($data|Where-Object {$_.event -eq 'participant.join' -and $_.actor -eq $id})
                    if($join.Count -ne 1 -or $join[0].value -notin 0,1){throw "No unique team assignment for voter $id"}
                    $join[0].value
                })
                $point=@($data|Where-Object event -eq 'score.team')
                if($record.voterTeams[0] -eq $record.voterTeams[1] -or $point.Count -ne 1 -or
                    $point[0].actor -ne $record.winnerId -or $point[0].value -ne 1 -or $point[0].ms -ne $record.winMs){
                    throw "Expected opposing voters and one team point for $($winner.Name) in round $number"
                }
            }
            Write-Host "$($winner.Name) won $Mode round $number at $($win[0].ms) ms. Waiting for results to return both clients."
            $proof.Report.rounds+=$record
            $null=Wait-ShippingServer $travel $number
            $fresh=Wait-ShippingServer 'LogNet: Join succeeded:' (2*($number+1)+$extra)
            $priorCloses=[regex]::Matches($fresh,'UNetConnection::Close:').Count
            Wait-ShippingStep $proof 3800
            $newRoom=(Read-ShippingServer) -split $travel|Select-Object -Last 1
            if($newRoom -notmatch "FRONT stage=Room mode=$Mode arena=Foundry goal=1 bits=0\b" -or
               $newRoom -notmatch 'SESSION joined slot=1 players=2' -or $newRoom -match 'ROOM dedicated (ready|countdown)|FRONT live'){
                throw 'Missing fresh two-player wait after results'
            }
            foreach($client in $players){Assert-ShippingLink $client $true}
        }
        foreach($client in $players){
            Send-ShippingKeys $proof $client Escape
            $left=if($client.Name -eq 'First'){$priorCloses+1}else{$priorCloses+2}
            $null=Wait-ShippingServer 'UNetConnection::Close:' $left
            Wait-ShippingStep $proof 1800
            Assert-ShippingLink $client $false
            if(Get-ChildItem -LiteralPath $client.Dir -Recurse -File -Filter '*.jsonl'){throw 'Unexpected solo match on a network client'}
            Exit-ShippingSetup $proof $client
        }
    }finally{
        if($job){
            [IO.File]::WriteAllText($stopFile,'stop')
            $null=Wait-Job -Job $job -Timeout 100
            if($job.State -in 'NotStarted','Running'){throw "QA server did not stop. Review $($proof.Dir)"}
            try{Receive-Job -Job $job |Set-Content -LiteralPath "$($proof.Dir)\Bridge.log"}
            finally{Remove-Job -Job $job}
        }
    }
    if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777){throw 'QA container is still present'}
    if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'UDP bridge did not exit'}
    $final=Get-Content -LiteralPath $serverLog -Raw
    Assert-ShippingDenials $final -Final
    if([regex]::Matches($final,'LogNet: Join succeeded:').Count -ne (6+$extra) -or
       [regex]::Matches($final,$countdown).Count -ne 2 -or
       [regex]::Matches($final,$running).Count -ne 2 -or
       [regex]::Matches($final,$travel).Count -ne 2 -or
       [regex]::Matches($final,'UNetConnection::Close:').Count -ne ($priorCloses+2) -or
       [regex]::Matches($final,'STATS finished events=\d+ dropped=0').Count -ne 3 -or
       $final -match 'Fatal error|Ensure condition failed|Error: (ROOM|SESSION)|ROOM dedicated countdown canceled'){
        throw 'Incomplete server record'
    }
    Confirm-ShippingHistory $proof.Report $proof.Dir $ImageTag $Mode
    foreach($record in $proof.Report.rounds){
        $part=($final -split "STATS session=$($record.session)",2)[1] -split 'STATS finished',2|Select-Object -First 1
        $times=foreach($marker in $countdown,$running,$travel){
            if($part -notmatch "(?m)^\[([0-9.:-]+)\].*$marker"){throw "Missing clock for $marker"}
            [datetime]::ParseExact($Matches[1],'yyyy.MM.dd-HH.mm.ss:fff',[CultureInfo]::InvariantCulture)
        }
        $record.countdownMs=($times[1]-$times[0]).TotalMilliseconds
        $record.resultsMs=($times[2]-$times[1]).TotalMilliseconds-$record.winMs
        if($record.countdownMs -lt 2600 -or $record.countdownMs -gt 4000 -or $record.resultsMs -lt 14500 -or $record.resultsMs -gt 18000){
            throw 'Unexpected countdown or results duration'
        }
    }
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
if($Replacement){Write-Output 'PASS third guest denied at capacity, same process recovered a vacant seat and won the rematch.'}
if($Mode -eq 'TDM'){Write-Output 'PASS TDM, opposing voters and one attributable team point per match.'}
"PASS Shipping room, two active clients voted twice, each won once and all clients quit cleanly. Report $($proof.Dir)\report.json"
