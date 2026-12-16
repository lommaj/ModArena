#requires -Version 7.4
# Two stock Shipping clients, each on its own inactive Windows desktop.
# Server evidence comes from the matching local Docker image, with no
# gameplay test commands, menu bypass or client-side state manipulation.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Snapshot,
    [Parameter(Mandatory)][ValidatePattern('^Archive[a-zA-Z0-9_-]+$')][string]$ArchiveName,
    [ValidateSet('qa-shipping','qa-nodebug')][string]$ImageTag='qa-shipping'
)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\ShippingWindow.ps1"
$PackageRoot=(Resolve-Path -LiteralPath $PackageRoot).Path
if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'Loopback UDP 7777 is occupied'}
if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777){throw 'A Shipping QA container is already present'}
$proof=New-ShippingProof $PackageRoot Room
$proof.Report.snapshot=$Snapshot
$proof.Report.archive=$ArchiveName
$proof.Report.image="modarena-server:$ImageTag"
$container="modarena-local-7777-$ImageTag"
$stopFile="$($proof.Dir)\stop.txt"
$serverLog="$($proof.Dir)\Server.log"
$job=$null

function Read-ShippingServer {
    if($job.State -ne 'Running'){throw "Server job ended during play ($($job.State))"}
    $rows=& wsl.exe -d ModArenaDocker -u root --exec docker logs $container 2>&1
    if($LASTEXITCODE){throw 'Could not read the QA server log'}
    $text=$rows -join "`n"
    if($text -match 'Fatal error|Ensure condition failed|Error: (ROOM|SESSION)|ROOM dedicated countdown canceled|PreLogin failure:'){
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

try{
    $job=Start-ThreadJob -ArgumentList $PSScriptRoot,$PackageRoot,$Snapshot,$ArchiveName,$stopFile,$serverLog,$ImageTag -ScriptBlock {
        param($tools,$package,$snapshot,$archive,$stop,$server,$ImageTag)
        $ErrorActionPreference='Stop'
        & "$tools\DockerArena.ps1" -Step Play -Port 7777 -Mode DM -Arena Foundry -Goal 1 -Profile Foundry -Snapshot $snapshot -ArchiveName $archive -PackageRoot $package -ImageTag $ImageTag -StopFile $stop -ServerLog $server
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
        $proof.Report.rounds=@()
        $priorCloses=0
        $countdown='ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1'
        $running='FRONT live DM players=2 opponents=0'
        $travel='ROOM dedicated rematch players=2'
        foreach($number in 1,2){
            $winner=$proof.Clients[$number-1]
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
            foreach($client in $proof.Clients){Assert-ShippingLink $client $true}

            # Foundry DM starts on opposite sides of the same center lane.
            # Use only normal inputs. The other player scores the rematch.
            foreach($client in $proof.Clients){
                $client.UI.Key(87,$true)
                $proof.Report.keys+="$($client.Name) W held"
            }
            try{Start-Sleep -Milliseconds 635}
            finally{foreach($client in $proof.Clients){$client.UI.Key(87,$false)}}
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
            Write-Host "$($winner.Name) won round $number at $($win[0].ms) ms. Waiting for results to return both clients."
            $record=[ordered]@{session=$session;voters=$voters;winner=$winner.Name;winnerId=$win[0].actor
                victimId=$deaths[0].actor;winMs=$win[0].ms;ports=@($one.Report.playPort,$two.Report.playPort)}
            $proof.Report.rounds+=$record
            $null=Wait-ShippingServer $travel $number
            $fresh=Wait-ShippingServer 'LogNet: Join succeeded:' (2*($number+1))
            $priorCloses=[regex]::Matches($fresh,'UNetConnection::Close:').Count
            Wait-ShippingStep $proof 3800
            $newRoom=(Read-ShippingServer) -split $travel|Select-Object -Last 1
            if($newRoom -notmatch 'FRONT stage=Room mode=DM arena=Foundry goal=1' -or
               $newRoom -notmatch 'SESSION joined slot=1 players=2' -or $newRoom -match 'ROOM dedicated (ready|countdown)|FRONT live'){
                throw 'Missing fresh two-player wait after results'
            }
            foreach($client in $proof.Clients){Assert-ShippingLink $client $true}
        }
        foreach($client in $proof.Clients){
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
    if([regex]::Matches($final,'LogNet: Join succeeded:').Count -ne 6 -or
       [regex]::Matches($final,$countdown).Count -ne 2 -or
       [regex]::Matches($final,$running).Count -ne 2 -or
       [regex]::Matches($final,$travel).Count -ne 2 -or
       [regex]::Matches($final,'UNetConnection::Close:').Count -ne ($priorCloses+2) -or
       [regex]::Matches($final,'STATS finished events=\d+ dropped=0').Count -ne 3 -or
       $final -match 'Fatal error|Ensure condition failed|Error: (ROOM|SESSION)|ROOM dedicated countdown canceled|PreLogin failure:'){
        throw 'Incomplete server record'
    }
    $streams=@(Get-ChildItem -LiteralPath "$($proof.Dir)\Server.stats" -Filter '*.jsonl' -File)
    if($streams.Count -ne 3){throw 'Expected two complete matches and a fresh waiting room'}
    foreach($file in $streams){
        $rows=@(Get-Content -LiteralPath $file.FullName|ConvertFrom-Json)
        $seq=0
        foreach($entry in $rows){
            if($entry.session -ne $file.BaseName -or $entry.seq -ne (++$seq)){throw 'Nonconsecutive server telemetry'}
        }
        if($rows[0].event -ne 'round.open' -or $rows[-1].event -ne 'round.close' -or
            @($rows|Where-Object event -eq participant.join).Count -ne 2 -or
            @($rows|Where-Object event -eq participant.leave).Count -ne 2){throw 'Incomplete roster history'}
        $match=$proof.Report.rounds|Where-Object {$_.session -eq $file.BaseName}
        $wins=@($rows|Where-Object event -eq round.win)
        if($match){
            if($wins.Count -ne 1 -or $wins[0].actor -ne $match.winnerId -or $wins[0].ms -ne $match.winMs){throw 'Result changed after the win'}
            $match.events=$rows.Count
        }else{
            if($rows[-1].ms -ne 0 -or $wins.Count){throw 'Unexpected gameplay in the fresh room'}
            $proof.Report.finalRoom=$file.BaseName
        }
    }
    foreach($record in $proof.Report.rounds){
        if(!$record.events){throw 'Missing completed game telemetry'}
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
    $proof.Report.actorChannelFailures=[regex]::Matches($final,'Actor channel failed').Count
    if($proof.Report.actorChannelFailures){
        if($ImageTag -eq 'qa-nodebug' -or $final -match 'Actor channel failed:(?![^\r\n]*GameplayDebuggerCategoryReplicator)'){
            throw 'Server reported an actor channel failure'
        }
        Write-Warning 'The Development server attempted to replicate gameplay-debugger actors to Shipping clients.'
    }
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
"PASS Shipping room, two clients joined through the menus, both voted twice, each won once and both quit cleanly. Report $($proof.Dir)\report.json"
