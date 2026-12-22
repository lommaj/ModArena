#requires -Version 7.4
# Two room seats and an optional replacement, each on a private inactive desktop.
# Server evidence comes from the matching local Docker image, with no
# gameplay test commands, menu bypass or client-side state manipulation.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [switch]$InstallPair,
    [switch]$PassThru,
    [switch]$BackToBase,
    [ValidateNotNullOrEmpty()][string]$ReviewedFixture,
    [switch]$CatalogPack,
    [switch]$ArtPack,
    [switch]$ResourcePack,
    [switch]$IntervalPack,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Snapshot,
    [Parameter(Mandatory)][ValidatePattern('^Archive[a-zA-Z0-9_-]+$')][string]$ArchiveName,
    [ValidatePattern('^(?-i:qa-[a-z0-9][a-z0-9-]{0,40})\z')][string]$ImageTag='qa-shipping',
    [switch]$Replacement,
    [switch]$RebindFirst,
    [switch]$Armor,
    [switch]$SaltOvertime,
    [switch]$RelayRoster,
    [ValidateSet('DM','TDM','INSTAGIB','FREEZE','INSTAFREEZE','SURGE','CTF','RELAY','SALTRUN','CIRCUIT')][string]$Mode='DM',
    [ValidateSet('Foundry','Conduit','Saltworks','Sunlock','Cableworks')][string]$Arena
)
$ErrorActionPreference='Stop'
$Mode=$Mode.ToUpperInvariant()
if($IntervalPack){$ResourcePack=$true}
if($ResourcePack){$ArtPack=$true}
if($ArtPack){$CatalogPack=$true}
if($RelayRoster -and $Mode -ne 'RELAY'){throw 'Role checks require Relay'}
if($Armor -and $Mode -ne 'SALTRUN'){throw 'Armor checks require Salt Run'}
$freezeMatch=$Mode -in 'FREEZE','INSTAFREEZE'
. "$PSScriptRoot\ShippingWindow.ps1"
if($RelayRoster){. "$PSScriptRoot\ShippingRoleCycle.ps1"}
. "$PSScriptRoot\ShippingObjectives.ps1"
. "$PSScriptRoot\ShippingSolo.ps1"
. "$PSScriptRoot\ShippingRoomHistory.ps1"
if($RebindFirst){
    if($Mode -ne 'DM' -or !$InstallPair -or !$Replacement -or !$BackToBase -or $ReviewedFixture){
        throw 'Use -RebindFirst with -Mode DM -InstallPair -Replacement -BackToBase.'
    }
    . "$PSScriptRoot\ShippingControls.ps1"
}
if($Mode -in 'CTF','RELAY'){. "$PSScriptRoot\ShippingFlagRoute.ps1"}
if($Mode -eq 'SALTRUN'){. "$PSScriptRoot\ShippingSaltRoute.ps1"}
$rules=Get-ShippingRules $Mode $Arena
$matchesToPlay=2
if($SaltOvertime){
    if($Mode -ne 'SALTRUN' -or !$InstallPair -or !$Armor -or $Replacement -or $BackToBase){
        throw 'Use -SaltOvertime with -Mode SALTRUN -Armor -InstallPair for one seven-round series.'
    }
    . "$PSScriptRoot\ShippingOvertimeAudit.ps1"
    $matchesToPlay=1
    $rules.goal=3
    $rules.stage=$rules.stage.Replace('goal=2 ','goal=3 ')
}
$communityArgs=@{}
if($Replacement){$communityArgs.Slots=2}
$clientFiles=$null
# The east Foundry start is 420 cm from Mega Health (112 cm pickup radius).
# Keep the base duel clear of it so the damage audit still requires exactly 100.
$advanceMs=if($Mode -in 'DM','TDM' -and $rules.arena -eq 'Foundry'){230}else{635}
if($CatalogPack -and !$ReviewedFixture){throw 'Use -CatalogPack with -ReviewedFixture from TestCatalogPack.ps1 -Export.'}
if($ReviewedFixture){
    if($Mode -ne 'DM' -or !$InstallPair -or !$BackToBase -or $Replacement){
        throw 'Reviewed profile proof requires DM -InstallPair -BackToBase with two seats and no replacement.'
    }
    . "$PSScriptRoot\ShippingReviewed.ps1"
    $fixture=(Get-Item -LiteralPath $ReviewedFixture).FullName
    $plan=Get-ShippingReviewedPlan $fixture -CatalogPack:$CatalogPack -ArtPack:$ArtPack -ResourcePack:$ResourcePack -IntervalPack:$IntervalPack
    $communityArgs=@{CommunityId=$plan.Id;HostReceipt=$plan.Receipt;HostReview=$plan.Review;CommunityRoot=$fixture}
    $clientFiles=$plan.Files
    $advanceMs=if($CatalogPack){550}else{530}
}
$expectedProfile=if($ReviewedFixture){("Community_"+$plan.Id).ToUpperInvariant()}else{$rules.profile.ToUpperInvariant()}
$PackageRoot=(Resolve-Path -LiteralPath $PackageRoot).Path
$saltTransfers=$Mode -eq 'SALTRUN' -and (Test-ShippingSaltTransfers $PackageRoot)
if($saltTransfers -and !$Armor){throw 'Use -Armor for Salt Run builds with item transfers.'}
if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'Loopback UDP 7777 is occupied'}
if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777){throw 'A Shipping QA container is already present'}
$proof=New-ShippingProof $PackageRoot Room -InstallPair:$InstallPair
$proof.Report.snapshot=$Snapshot
$proof.Report.archive=$ArchiveName
$proof.Report.image="modarena-server:$ImageTag"
$proof.Report.mode=$Mode
$proof.Report.arena=$rules.arena
$proof.Report.armor=[bool]$Armor
if($ReviewedFixture){
    $speed=if($CatalogPack){950}else{985}
    $proof.Report.reviewed=[ordered]@{profile=("Community_"+$plan.Id);review=$plan.Review;receipts=$plan.Receipt
        packages=@($plan.Items.Id);speed=$speed;advanceMs=$advanceMs}
    if($CatalogPack){
        $proof.Report.reviewed.catalog=$plan.Catalog
        $proof.Report.reviewed.catalogMask=$plan.CatalogMask
        $proof.Report.reviewed.catalogNames=$plan.CatalogNames
    }
}
if($RelayRoster){$proof.Report.relayRoster=$true}
if($saltTransfers -and !$SaltOvertime){$proof.Report.saltTransfers=$true}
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

try{
    $job=Start-ThreadJob -ArgumentList $PSScriptRoot,$PackageRoot,$Snapshot,$ArchiveName,$stopFile,$serverLog,$ImageTag,$Mode,$rules,$communityArgs -ScriptBlock {
        param($tools,$package,$snapshot,$archive,$stop,$server,$ImageTag,$Mode,$rules,$communityArgs)
        $ErrorActionPreference='Stop'
        & "$tools\DockerArena.ps1" -Step Play -Port 7777 -Mode $Mode -Arena $rules.arena -Goal $rules.goal -Profile $rules.profile -Switches $rules.bits -Snapshot $snapshot -ArchiveName $archive -PackageRoot $package -ImageTag $ImageTag -StopFile $stop -ServerLog $server @communityArgs
    }
    try{
        $until=(Get-Date).AddSeconds(240)
        while(!($job.Output -match 'Windows UDP 127\.0\.0\.1:7777 to ModArenaDocker 127\.0\.0\.1:7777')){
            if($job.State -notin 'Running','NotStarted' -or (Get-Date) -gt $until){throw 'Loopback server did not start'}
            Start-Sleep -Milliseconds 400
        }
        if($Replacement -and (Read-ShippingServer) -notmatch 'ModArena Server starting: [^\r\n]*\bslots=2 bots=0\b'){
            throw 'Expected two human seats for the capacity check'
        }
        Write-Host 'Loopback server ready'
        $one=Start-ShippingClient $proof First -ReviewedFiles $clientFiles
        $two=Start-ShippingClient $proof Second -ReviewedFiles $clientFiles
        if($RebindFirst){Set-ShippingRoomControls $proof $one}
        Assert-ShippingLink $one $false
        Assert-ShippingLink $two $false
        foreach($client in $proof.Clients){
            if($CatalogPack){Send-ShippingKeys $proof $client M,Left,Down,Enter}
            elseif($ReviewedFixture){Send-ShippingKeys $proof $client M,Left,Left,Down,Enter}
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
        $running="FRONT live $($rules.playlist) players=2 opponents=0"
        $travel='ROOM dedicated rematch players=2'
        foreach($number in 1..$matchesToPlay){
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

            if($RelayRoster){Invoke-ShippingRoleCycle $proof $players}
            if($SaltOvertime){
                Invoke-ShippingOvertime $proof $players $voters $session $container
            }elseif($rules.special){
                Invoke-ShippingObjective $proof $players $number $Mode $rules $voters $session $container -Armor:$Armor
            }else{
                $points=if($freezeMatch){$rules.goal}else{1}
                for($point=1;$point -le $points;$point++){
                    # These Foundry modes start on opposite sides of the center lane.
                    # Use only normal inputs. The other player scores the rematch.
                    foreach($client in $players){
                        $custom=$RebindFirst -and $client.Name -eq 'First'
                        $client.UI.Key( ($custom ? 49 : 87),$true)
                        $proof.Report.keys+="$($client.Name) $($custom ? '1' : 'W') held"
                    }
                    try{Start-Sleep -Milliseconds $advanceMs}
                    finally{
                        foreach($client in $players){
                            $custom=$RebindFirst -and $client.Name -eq 'First'
                            $client.UI.Key( ($custom ? 49 : 87),$false)
                        }
                    }
                    Wait-ShippingStep $proof 400
                    $custom=$RebindFirst -and $winner.Name -eq 'First'
                    $proof.Report.keys+="$($winner.Name) $($custom ? '2' : 'primary') held"
                    if($custom){$winner.UI.Key(50,$true)}else{$winner.UI.Primary($true)}
                    try{Wait-ShippingStep $proof ($freezeMatch ? 1050 : 3600)}
                    finally{if($custom){$winner.UI.Key(50,$false)}else{$winner.UI.Primary($false)}}
                    if(!$freezeMatch){continue}
                    $deadline=[datetime]::UtcNow.AddSeconds(4)
                    do{
                        Wait-ShippingStep $proof 150
                        $progress=@(Get-ShippingEvents $container $session)
                        $scores=@($progress|Where-Object event -eq 'score.team')
                        $finished='round.win' -in $progress.event
                        if($scores.Count -ge $point -and ($point -lt $points -or $finished)){break}
                    }while([datetime]::UtcNow -lt $deadline)
                    if($scores.Count -ne $point -or $scores[-1].actor -ne $voters[$number-1] -or
                       $scores[-1].value -ne $point -or $finished -ne ($point -eq $points)){
                        throw "Unexpected $Mode score after point $point in match $number"
                    }
                    if(!$finished){Wait-ShippingStep $proof 2500}
                }
            }
            $data=@(Get-ShippingEvents $container $session)
            $win=@($data|Where-Object event -eq round.win)
            if($win.Count -ne 1 -or $win[0].actor -ne $voters[$number-1] -or $win[0].ms -le 0 -or
               $data[0].map -ne $rules.arena -or $data[0].profile -ne $expectedProfile){
                throw "Expected a verified $Mode win by $($winner.Name) in match $number. Check server timeline."
            }
            $record=[ordered]@{session=$session;voters=$voters;winner=$winner.Name;winnerId=$win[0].actor
                opponentId=$voters[2-$number];winMs=$win[0].ms;ports=@($one.Report.playPort,$two.Report.playPort)}
            if($saltTransfers -and !$SaltOvertime){$record.saltTransfers=$true}
            if($Mode -in 'TDM','CTF','RELAY','SALTRUN' -or $freezeMatch){
                $record.voterTeams=@(Get-ShippingSides $data $voters)
                if($SaltOvertime){
                    $record.winnerTeam=$record.voterTeams[0]
                    $proof.Report.voters=$voters
                }
                if($record.voterTeams[0] -eq $record.voterTeams[1]){throw 'Voters on the same team'}
            }elseif('score.team' -in $data.event){throw "Individual $Mode match awarded a team point"}
            if(!$rules.special){$record.victimId=$record.opponentId}
            Write-Host "$($winner.Name) won $Mode round $number at $($win[0].ms) ms. Waiting for results to return both clients."
            $proof.Report.rounds+=$record
            $null=Wait-ShippingServer $travel $number
            $fresh=Wait-ShippingServer 'LogNet: Join succeeded:' (2*($number+1)+$extra)
            $priorCloses=[regex]::Matches($fresh,'UNetConnection::Close:').Count
            Wait-ShippingStep $proof 3800
            $newRoom=(Read-ShippingServer) -split $travel|Select-Object -Last 1
            if($newRoom -notmatch $rules.stage -or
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
            if($BackToBase -and $client.Name -eq 'First'){
                Wait-ShippingStep $proof 2600
                if($ReviewedFixture){Send-ShippingKeys $proof $client M,Down,Down,Enter}
                $proof.Report.baseReturn=[ordered]@{}
                Invoke-ShippingSolo $proof $client $proof.Report.baseReturn
            }else{Exit-ShippingSetup $proof $client}
        }
    }finally{
        if($job){
            [IO.File]::WriteAllText($stopFile,'stop')
            $null=Wait-Job -Job $job -Timeout 100
            if($job.State -in 'NotStarted','Running'){throw "QA server did not stop. Review $($proof.Dir)"}
            try{Receive-ShippingBridge -Job $job |Set-Content -LiteralPath "$($proof.Dir)\Bridge.log"}
            finally{Remove-Job -Job $job}
        }
    }
    if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777){throw 'QA container is still present'}
    if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'UDP bridge did not exit'}
    $final=Get-Content -LiteralPath $serverLog -Raw
    Assert-ShippingDenials $final -Final
    if([regex]::Matches($final,'LogNet: Join succeeded:').Count -ne (2*($matchesToPlay+1)+$extra) -or
       [regex]::Matches($final,$countdown).Count -ne $matchesToPlay -or
       [regex]::Matches($final,$running).Count -ne $matchesToPlay -or
       [regex]::Matches($final,$travel).Count -ne $matchesToPlay -or
       [regex]::Matches($final,'UNetConnection::Close:').Count -ne ($priorCloses+2) -or
       [regex]::Matches($final,'STATS finished events=\d+ dropped=0').Count -ne ($matchesToPlay+1) -or
       $final -match 'Fatal error|Ensure condition failed|Error: (ROOM|SESSION)|ROOM dedicated countdown canceled'){
        throw 'Incomplete server record'
    }
    if($SaltOvertime){Confirm-ShippingOvertime $proof.Report $proof.Dir}
    else{Confirm-ShippingHistory $proof.Report $proof.Dir $ImageTag $Mode}
    if($ReviewedFixture){
        $proof.Report.reviewed.logins=@(Get-ShippingReviewedLogins $final -CatalogPack:$CatalogPack -ArtPack:$ArtPack -ResourcePack:$ResourcePack -IntervalPack:$IntervalPack)
        Confirm-ShippingReviewed $proof.Report $proof.Dir
    }
    if($saltTransfers -and !$SaltOvertime){Confirm-ShippingSaltKeys $proof.Report}
    if($RelayRoster){Confirm-ShippingRoleCycle $proof.Report}
    if($RebindFirst){Confirm-ShippingRoomControls $proof.Report $proof.Dir}
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
if($PassThru){[pscustomobject]@{Run=(Split-Path -Leaf $proof.Dir);Mode=$Mode;Arena=$rules.arena};return}
if($SaltOvertime){"PASS seven rounds, 4-3, fresh two-seat lobby and clean exit. Report $($proof.Dir)\report.json";return}
if($Replacement){Write-Output 'PASS third guest denied at capacity, same process recovered a vacant seat and won the rematch.'}
if($Mode -eq 'TDM'){Write-Output 'PASS TDM, opposing voters and one attributable team point per match.'}
if($freezeMatch){Write-Output "PASS $Mode, one opposing player frozen per round, no deaths or frags and $($rules.goal) team points per match."}
if($Mode -eq 'INSTAGIB'){Write-Output 'PASS INSTAGIB, one hit and one individual frag per match.'}
"PASS Shipping room, two active clients voted twice, each won once and all clients quit cleanly. Report $($proof.Dir)\report.json"
