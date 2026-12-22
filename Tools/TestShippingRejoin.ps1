#requires -Version 7.4
# Two separate ZIP installs, new profiles and private, inactive desktops.
# No test mode or travel command is passed to either Shipping game.
[CmdletBinding()]
param(
    [string]$PackageRoot='D:\MA\ArenaPackages\Shipping\20261216-152918',
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Snapshot='SeatRooms',
    [ValidatePattern('^Archive[a-zA-Z0-9_-]+$')][string]$ArchiveName='ArchiveSeatRooms',
    [ValidatePattern('^(?-i:qa-[a-z0-9][a-z0-9-]{0,40})\z')][string]$ImageTag='qa-seatrooms'
)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\ShippingWindow.ps1"
. "$PSScriptRoot\ShippingObjectives.ps1"
. "$PSScriptRoot\ShippingSaltRoute.ps1"
$PackageRoot=(Resolve-Path -LiteralPath $PackageRoot).Path
if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'UDP 7777 is occupied'}
if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777){throw 'QA server already running'}
if(!(Test-Path -LiteralPath "$PackageRoot\Project\Source\ModArena\Conversion\SaltSeats.cpp") -or
   !(Select-String -LiteralPath "$PackageRoot\Project\Source\ModArena\ArenaSession.cpp" -SimpleMatch 'participant.resume' -Quiet)){
    throw 'Expected a frozen package with Salt seat restoration and participant.resume'
}
$zip=(Get-FileHash -LiteralPath "$PackageRoot\ModArena-Windows.zip").Hash
if((Get-Content -LiteralPath "$PackageRoot\ModArena-Windows.zip.sha256" -Raw).Trim() -ne "$zip  ModArena-Windows.zip"){
    throw 'Unexpected Windows ZIP digest'
}
$proof=New-ShippingProof $PackageRoot Rejoin -InstallPair
$proof.Report.zip=$zip
$proof.Report.snapshot=$Snapshot
$proof.Report.archive=$ArchiveName
$proof.Report.image="modarena-server:$ImageTag"
$proof.Report.mode='SALTRUN'
$proof.Report.arena='Saltworks'
$container="modarena-local-7777-$ImageTag"
$stop="$($proof.Dir)\stop.txt"
$log="$($proof.Dir)\Server.log"
$job=$null
$countdown='ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1'
$buy='FLOW server phase=Buy cause=StartGame serial=2 seconds=20\b'
$live='FLOW server phase=Live cause=Timeout serial=3 seconds=80\b'
$failure='Fatal error|Ensure condition failed|Actor channel failed|PreLogin failure:|SALT seat rejected|Error: (ROOM|SESSION|FLOW)|ROOM dedicated countdown canceled|FLOW rejected|cause=RosterLost|phase=RoundEnd'

function Read-SeatServer {
    if($job.State -ne 'Running'){throw "QA server job ended during play ($($job.State))"}
    $rows=& wsl.exe -d ModArenaDocker -u root --exec docker logs $container 2>&1
    if($LASTEXITCODE){throw 'Failed to inspect the QA server'}
    $text=$rows -join [Environment]::NewLine
    if($text -match $failure){throw "Server error. $($Matches[0])"}
    $text
}

function Wait-SeatMarker([string]$Pattern,[int]$Count=1,[int]$Seconds=30){
    $until=(Get-Date).AddSeconds($Seconds)
    do{
        Wait-ShippingStep $proof 280
        $text=Read-SeatServer
        $n=[regex]::Matches($text,$Pattern).Count
        if($n -eq $Count){return $text}
        if($n -gt $Count){break}
    }while((Get-Date) -lt $until)
    throw "Expected $Count x $Pattern, found $n"
}

function Assert-SeatWindow($Client,[bool]$Connected){
    if(!$Client.UI.Find() -or $Client.UI.Window.ToInt64() -ne $Client.Report.hwnd -or
       $Client.UI.Game.Id -ne $Client.Report.pid){throw "$($Client.Name) changed game process or window"}
    $sockets=@(Get-NetUDPEndpoint | Where-Object OwningProcess -eq $Client.Report.pid)
    if(!$Connected){
        if($sockets.Count){throw "$($Client.Name) still connected on setup"}
        return
    }
    if($sockets.Count -ne 1 -or $sockets[0].LocalAddress -ne '127.0.0.1'){throw 'Expected one loopback game endpoint'}
    $sockets[0].LocalPort
}

function Confirm-SeatEvents($Rows,[string]$Session,[int]$First,[int]$Second,[switch]$Closed){
    $seq=0
    foreach($row in $Rows){
        if($row.seq -ne (++$seq) -or $row.session -cne $Session -or $row.map -ne 'Saltworks' -or $row.profile -ne 'FOUNDRY' -or
           $row.event -match '^(score\.|round\.win|participant\.(team|fall)|impact\.)'){
            throw "Unexpected session, sequence, score or match state at event $seq"
        }
    }
    $joins=@($Rows|Where-Object event -eq 'participant.join')
    $resume=@($Rows|Where-Object event -eq 'participant.resume')
    $leaves=@($Rows|Where-Object event -eq 'participant.leave')
    if($joins.Count -ne 3 -or $resume.Count -ne 1 -or $resume[0].value -ne $First -or
       $joins[0].actor -ne $First -or $joins[1].actor -ne $Second -or
       $joins[2].actor -ne $resume[0].actor -or $joins[2].seq+1 -ne $resume[0].seq -or
       ($joins.value -join ',') -cne '0,1,0' -or @($joins.actor|Sort-Object -Unique).Count -ne 3){
        throw 'Expected a new participant linked to the original attacker and the same defending player'
    }
    $new=$resume[0].actor
    $expected=if($Closed){"$First,$new,$Second"}else{"$First"}
    if(($leaves.actor -join ',') -ne $expected -or $leaves[0].seq -le $joins[1].seq -or
       $leaves[0].seq -ge $joins[2].seq -or $leaves[0].ms -ne $resume[0].ms){
        throw 'Unexpected disconnect order or running game clock during reservation'
    }
    $wallet=@($Rows|Where-Object event -like 'salt.*')
    $expected=@("salt.credits/$First/4","salt.credits/$Second/4",
        "salt.kit/$First/1","salt.credits/$First/2","salt.kit/$Second/2","salt.credits/$Second/0",
        "salt.armor/$new/25","salt.credits/$new/0","salt.kit/$new/3","salt.credits/$new/1")
    $actual=$wallet|ForEach-Object {"$($_.event)/$($_.actor)/$($_.value)"}
    if(($expected -join ',') -cne ($actual -join ',') -or $wallet[5].seq -ge $leaves[0].seq -or
       $wallet[6].seq -le $resume[0].seq){throw "Unexpected economy or extra award. $actual"}
    $spawns=@($Rows|Where-Object {$_.event -eq 'participant.spawn' -and $_.seq -gt $resume[0].seq})
    if($spawns.Count -ne 2 -or $spawns[0].seq -le $wallet[-1].seq -or
       ($spawns.actor|Sort-Object) -join ',' -ne (($new,$Second|Sort-Object) -join ',') -or
       $spawns[0].ms -lt 19500 -or $spawns[0].ms -gt 21000 -or $spawns[1].ms -ne $spawns[0].ms){
        throw 'Expected two Live spawns after the full Buy phase and no extra life on rejoin'
    }
    if($Closed -and ($leaves[1].seq -le $spawns[-1].seq -or $Rows[-1].event -ne 'round.close')){
        throw 'Expected both clients to leave after Live and a closed session'
    }
    [ordered]@{session=$Session;voters=@($First,$Second);newId=$new;joins=$joins;resume=$resume[0]
        leaves=$leaves;economy=$wallet;live=$spawns}
}

try{
    $job=Start-ThreadJob -ArgumentList $PSScriptRoot,$PackageRoot,$Snapshot,$ArchiveName,$stop,$log,$ImageTag -ScriptBlock {
        param($tools,$package,$snapshot,$archive,$stop,$server,$tag)
        $ErrorActionPreference='Stop'
        & "$tools\DockerArena.ps1" -Step Play -Port 7777 -Mode SALTRUN -Arena Saltworks -Slots 2 -Goal 2 -Profile Foundry -Switches 0 -Snapshot $snapshot -ArchiveName $archive -PackageRoot $package -ImageTag $tag -StopFile $stop -ServerLog $server
    }
    try{
        $until=(Get-Date).AddSeconds(240)
        while(!($job.Output -match 'Windows UDP 127\.0\.0\.1:7777 to ModArenaDocker 127\.0\.0\.1:7777')){
            if($job.State -notin 'Running','NotStarted' -or (Get-Date) -gt $until){throw 'Loopback server did not start'}
            Start-Sleep -Milliseconds 400
        }
        # Only a two-seat dedicated room reserves a disconnected player's place.
        if((Read-SeatServer) -notmatch 'ModArena Server starting: [^\r\n]*\bslots=2 bots=0\b'){throw 'Expected two human seats for rejoin'}
        $one=Start-ShippingClient $proof First
        $two=Start-ShippingClient $proof Second
        $ports=@()
        foreach($client in $proof.Clients){
            Assert-SeatWindow $client $false
            Send-ShippingKeys $proof $client J,Enter
            $null=Wait-SeatMarker 'SESSION joined slot=\d+ players=\d+' ($ports.Count+1)
            Wait-ShippingStep $proof 1400
            $ports+=Assert-SeatWindow $client $true
        }
        if($ports[0] -eq $ports[1] -or (Read-SeatServer) -match 'ROOM dedicated ready|ROOM dedicated countdown|FRONT live'){
            throw 'Expected two separate guests in an untouched lobby'
        }
        Send-ShippingKeys $proof $one Enter
        $null=Wait-SeatMarker 'ROOM dedicated ready id=\d+ value=1'
        Wait-ShippingStep $proof 3500
        if((Read-SeatServer) -match 'ROOM dedicated countdown|FRONT live'){throw 'One guest started the game'}
        Send-ShippingKeys $proof $two Enter
        $ready=Wait-SeatMarker $buy
        $votes=@([regex]::Matches($ready,'ROOM dedicated ready id=(\d+) value=1')|ForEach-Object {[int]$_.Groups[1].Value})
        if($votes.Count -ne 2 -or $votes[0] -eq $votes[1] -or $ready -notmatch $countdown -or
           $ready -notmatch 'STATS session=([A-F0-9]{32})'){throw 'Missing distinct votes, countdown or stats session'}
        $session=$Matches[1]
        $original,$guard=$votes
        Wait-ShippingStep $proof 650
        Send-ShippingSaltPurchase $proof $one 1
        $null=Wait-SeatMarker "SALT trade id=$original kit=1 credits=2\b" 1 6
        Send-ShippingSaltPurchase $proof $two 2
        $null=Wait-SeatMarker "SALT trade id=$guard kit=2 credits=0\b" 1 6

        # In the dedicated pause menu row two is Leave for lobby.
        Send-ShippingKeys $proof $one Escape,Down,Down,Enter
        $null=Wait-SeatMarker 'SALT seat reserved' 1 8
        Wait-ShippingStep $proof 2900
        Assert-SeatWindow $one $false
        if((Assert-SeatWindow $two $true) -ne $ports[1]){throw 'Defender left while the attacker was offline'}
        # Trading Prism for Skip would normally be allowed. Buy is suspended.
        Send-ShippingSaltPurchase $proof $two 4 ' (while paused)'
        $hold=Read-SeatServer
        if($hold -match "$live|SALT seat (expired|restored)" -or [regex]::Matches($hold,'SALT trade id=').Count -ne 2){
            throw 'Unexpected progress or transaction while the seat was held'
        }
        Send-ShippingKeys $proof $one J,Enter
        $restored=Wait-SeatMarker 'SALT seat restored' 1 12
        if($restored -match "$live|SALT seat expired"){throw 'Buy ended before reconnect'}
        Wait-ShippingStep $proof 1600
        $ports+=Assert-SeatWindow $one $true
        if($ports[2] -eq $ports[1] -or (Assert-SeatWindow $two $true) -ne $ports[1]){throw 'Unexpected client sockets after reconnect'}
        $proof.Report.ports=$ports
        # Armor consumes exactly the two retained credits. The next trade
        # is possible only with the retained Wave's two-credit refund.
        Send-ShippingSaltPurchase $proof $one 3
        Send-ShippingSaltPurchase $proof $one 4
        $paid=Wait-SeatMarker 'SALT trade id=\d+ kit=3 credits=1\b' 1 6
        if($paid -notmatch 'SALT armor id=(\d+) armor=25 credits=0\b'){throw 'Restored wallet did not pay for armor'}
        $payer=[int]$Matches[1]
        if($payer -in $votes -or $paid -notmatch "SALT trade id=$payer kit=3 credits=1\b"){throw 'Wrong buyer after restoration'}
        $null=Wait-SeatMarker $live
        Wait-ShippingStep $proof 1000
        $rows=@(Get-ShippingEvents $container $session)
        $active=Confirm-SeatEvents $rows $session $original $guard
        if($active.newId -ne $payer){throw 'Purchase logs differ from the resumed participant'}
        $proof.Report.match=$active
        Write-Host "First returned as $payer, paid for armor, traded Wave and reached Live with Second."

        foreach($client in $proof.Clients){
            Send-ShippingKeys $proof $client Escape,Down,Down,Enter
            if($client.Name -eq 'First'){$null=Wait-SeatMarker 'SALT seat reserved' 2 8}
            else{$null=Wait-SeatMarker 'SALT seat expired' 1 8}
            Wait-ShippingStep $proof 1800
            Assert-SeatWindow $client $false
        }
        $null=Wait-SeatMarker 'STATS session=' 2
        foreach($client in $proof.Clients){
            Exit-ShippingSetup $proof $client
            if(Get-ChildItem -LiteralPath $client.Dir -Recurse -File -Filter '*.jsonl'){throw 'Unexpected local match on network client'}
        }
    }finally{
        if($job){
            [IO.File]::WriteAllText($stop,'stop')
            $null=Wait-Job -Job $job -Timeout 100
            if($job.State -in 'NotStarted','Running'){throw "QA server did not stop. Review $($proof.Dir)"}
            try{Receive-ShippingBridge -Job $job | Set-Content -LiteralPath "$($proof.Dir)\Bridge.log"}
            finally{Remove-Job -Job $job}
        }
    }
    if((& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777) -or
       (Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue)){throw 'QA container or UDP bridge still present'}
    $final=Get-Content -LiteralPath $log -Raw
    $seats=[regex]::Matches($final,'SALT seat (reserved|restored|expired)')|ForEach-Object {$_.Groups[1].Value}
    if($final -match $failure -or ($seats -join ',') -cne 'reserved,restored,reserved,expired' -or
       [regex]::Matches($final,'LogNet: Join succeeded:').Count -ne 3 -or
       [regex]::Matches($final,'ROOM dedicated ready id=').Count -ne 2 -or
       [regex]::Matches($final,$countdown).Count -ne 1 -or
       [regex]::Matches($final,$buy).Count -ne 1 -or [regex]::Matches($final,$live).Count -ne 1 -or
       [regex]::Matches($final,'SALT (trade|armor) id=').Count -ne 4 -or
       [regex]::Matches($final,'STATS finished events=\d+ dropped=0').Count -ne 2){
        throw 'Incomplete server evidence or unexpected session activity'
    }
    $closed=@(Get-Content -LiteralPath "$($proof.Dir)\Server.stats\$session.jsonl"|ConvertFrom-Json)
    $proof.Report.match=Confirm-SeatEvents $closed $session $original $guard -Closed
    $proof.Report.seats=$seats
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
"PASS Shipping Salt Run rejoin. Two ZIP clients used their original windows and quit via setup. Report $($proof.Dir)\report.json"
