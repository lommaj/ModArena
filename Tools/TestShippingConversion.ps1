#requires -Version 7.4
# Exercise an ordinary two-player Shipping session on private inactive desktops.
# The only server is the paired QA image bridged to 127.0.0.1:7777.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [switch]$InstallPair,
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]{1,22}\z')][string]$Snapshot,
    [Parameter(Mandatory)][ValidatePattern('^Archive[A-Za-z0-9_-]*\z')][string]$ArchiveName,
    [ValidatePattern('^(?-i:qa-[a-z0-9][a-z0-9-]{0,40})\z')][string]$ImageTag='qa-shipping',
    [ValidateSet('SALTRUN','RELAY','SURGE')][string]$Mode='SALTRUN',
    [ValidateSet('Saltworks','Sunlock','Cableworks','Conduit')][string]$Arena,
    [ValidateSet('Foundry','Surge')][string]$Profile,
    [ValidateRange(2,2)][int]$Goal=2,
    [ValidateSet(0,2)][int]$Switches,
    [switch]$RelaySupport
)
$ErrorActionPreference='Stop'
$Mode=$Mode.ToUpperInvariant()
if($RelaySupport -and $Mode -ne 'RELAY'){throw 'Support checks require RELAY'}
$spec=switch($Mode){
    SALTRUN {@{maps=@('Saltworks');class='SaltRunMode';playlist='SALTRUN';profile='Foundry';bits=0;pack='salt';kits=@(1,2)}}
    RELAY   {@{maps=@('Sunlock','Cableworks');class='RelayMode';playlist='CTF';profile='Foundry';bits=0;pack='relay';kits=@(0,1)}}
    SURGE   {@{maps=@('Conduit');class='SurgeMode';playlist='DM';profile='Surge';bits=2;pack='surge';kits=@(0,0)}}
}
if(!$Arena){$Arena=$spec.maps[0]}
if(!$Profile){$Profile=$spec.profile}
if(!$PSBoundParameters.ContainsKey('Switches')){$Switches=$spec.bits}
if($Arena -notin $spec.maps -or $Profile -ne $spec.profile -or $Switches -ne $spec.bits){
    throw "Expected $Mode with $($spec.maps -join ' or '), profile $($spec.profile) and switches $($spec.bits)"
}
$Arena=$spec.maps|Where-Object {$_ -eq $Arena}
$Profile=$spec.profile
. "$PSScriptRoot\ShippingWindow.ps1"

# ShippingWindow deliberately limits keys. Add the three role/shop keys and E here
# and verify the private game's window and PID again for each event.
if(!('ArenaConversionKeys' -as [type])){
Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
public static class ArenaConversionKeys {
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out int pid);
    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint code,uint kind);
    [DllImport("user32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool PostMessage(IntPtr h,uint message,IntPtr key,IntPtr data);
    public static void Key(IntPtr h,int game,int key,bool down){
        if((key!=49 && key!=50 && key!=51 && key!=69) || h==IntPtr.Zero || GetWindowThreadProcessId(h,out int pid)==0 || pid!=game)
            throw new InvalidOperationException("Missing private game window or invalid key");
        int flags=1|((int)MapVirtualKey((uint)key,0)<<16);
        if(!down) flags|=unchecked((int)0xC0000000);
        if(!PostMessage(h,down?0x100u:0x101u,(IntPtr)key,(IntPtr)flags)) throw new Win32Exception();
    }
}
'@
}

function Send-ConversionKey($Client,[ValidateSet('1','2','3','E')][string]$Button){
    $ui=$Client.UI
    foreach($down in $true,$false){
        if(!$ui.Find()){throw 'Private UE window lost'}
        [ArenaConversionKeys]::Key($ui.Window,$ui.Game.Id,[int][char]$Button,$down)
        if($down){Start-Sleep -Milliseconds 125}
    }
    $proof.Report.keys+="$($Client.Name) $Button"
    Wait-ShippingStep $proof 370
}

function Assert-ConversionLink($Client,[bool]$Online){
    if(!$Client.UI.Find()){throw "$($Client.Name) lost the game window"}
    $sockets=@(Get-NetUDPEndpoint|Where-Object OwningProcess -eq $Client.UI.Game.Id)
    if(!$Online){
        if($sockets.Count){throw "$($Client.Name) unexpected network socket outside play"}
        return
    }
    if($sockets.Count -ne 1 -or $sockets[0].LocalAddress -ne '127.0.0.1' -or
       ($Client.Report.playPort -and $Client.Report.playPort -ne $sockets[0].LocalPort)){
        throw "$($Client.Name) expected a stable loopback game socket"
    }
    $Client.Report.playPort=$sockets[0].LocalPort
}

function Assert-ConversionLog([string]$Text){
    if($Text -match 'Fatal error|Ensure condition failed|Error: (ROOM|SESSION|FLOW)|ROOM dedicated (countdown canceled|rematch)|PreLogin failure:|Unknown arena|Profile unavailable'){
        throw "Server rejected the session or failed during play. $($Matches[0])"
    }
    $failures=@([regex]::Matches($Text,'(?i)Actor channel failed[^\r\n]*'))
    if($failures.Count -and ($ImageTag -cne 'qa-shipping' -or ($failures|Where-Object Value -notmatch 'GameplayDebuggerCategoryReplicator'))){
        throw 'Unexpected actor channel failure'
    }
    $proof.Report.debuggerChannelFailures=$failures.Count
}

function Read-ConversionLog {
    if($job.State -ne 'Running'){throw "Server job ended during play ($($job.State))"}
    $lines=& wsl.exe -d ModArenaDocker -u root --exec docker logs $container 2>&1
    if($LASTEXITCODE){throw 'Could not read the QA server log'}
    $text=$lines -join "`n"
    Assert-ConversionLog $text
    $text
}

function Wait-ConversionMarker([string]$Pattern,[int]$Count=1){
    $until=(Get-Date).AddSeconds(40)
    do{
        Wait-ShippingStep $proof 320
        foreach($peer in $proof.Clients){
            if($peer.UI.Game.HasExited -and !$peer.Report.normalExit){throw "Unexpected client exit $($peer.Name)"}
        }
        $text=Read-ConversionLog
        $n=[regex]::Matches($text,$Pattern).Count
        if($n -gt $Count -or (Get-Date) -gt $until){throw "Expected $Count x $Pattern, saw $n"}
    }until($n -eq $Count)
    Write-Host "Confirmed $Count x $Pattern"
    $text
}

function Get-ConversionTime([string]$Text,[string]$Pattern){
    $hits=[regex]::Matches($Text,"(?m)^\[([0-9.:-]+)\].*$Pattern")
    if($hits.Count -ne 1){throw "Expected one timestamp for $Pattern"}
    [datetime]::ParseExact($hits[0].Groups[1].Value,'yyyy.MM.dd-HH.mm.ss:fff',[CultureInfo]::InvariantCulture)
}

function Confirm-ConversionHistory {
    $text=Get-Content -LiteralPath $serverLog -Raw
    Assert-ConversionLog $text
    $files=@(Get-ChildItem -LiteralPath "$($proof.Dir)\Server.stats" -Filter '*.jsonl' -File)
    if($files.Count -ne 1 -or $files[0].BaseName -cne $session){throw 'Expected one matching session stream'}
    $rows=@(Get-Content -LiteralPath $files[0].FullName|ConvertFrom-Json)
    if($text -notmatch "STATS finished events=$($rows.Count) dropped=0\b" -or
       $rows[0].event -ne 'round.open' -or $rows[-1].event -ne 'round.close' -or
       $rows[1].event -ne 'mod.active' -or $rows[1].value -ne $Goal -or
       $rows[2].event -ne 'rules.switches' -or $rows[2].value -ne $Switches -or
       $rows.event -contains 'round.win'){throw 'Unexpected session metadata, winner or unflushed stats'}
    $seq=0
    $ms=0
    foreach($r in $rows){
        if($r.version -ne 1 -or $r.session -cne $session -or $r.seq -ne (++$seq) -or $r.ms -lt $ms -or
           $r.map -cne $Arena -or $r.profile -cne $Profile.ToUpperInvariant() -or ($r.actor -ge 0 -and $r.actor -notin $voters)){
            throw "Unexpected telemetry in $session at event $($r.seq)"
        }
        $ms=$r.ms
    }
    $joins=@($rows|Where-Object event -eq participant.join)
    $leaves=@($rows|Where-Object event -eq participant.leave)
    if($joins.Count -ne 2 -or $leaves.Count -ne 2 -or ($joins.actor -join ',') -ne ($voters -join ',') -or
       ($leaves.actor -join ',') -ne ($voters -join ',') -or ($joins|Where-Object ms -ne 0) -or $leaves[0].ms -le 0 -or
       ($Mode -ne 'SURGE' -and (($joins.value|Sort-Object) -join ',') -ne '0,1')){
        throw 'Expected both voters to join before play and leave after play'
    }
    foreach($id in $voters){
        $spawns=@($rows|Where-Object {$_.actor -eq $id -and $_.event -eq 'participant.spawn'})
        $join=$joins|Where-Object actor -eq $id
        if($spawns.Count -lt 2 -or $spawns[0].ms -ne 0 -or $spawns[0].seq -le $join.seq -or
           $spawns[1].seq -le $joins[1].seq -or $spawns[1].seq -ge $leaves[0].seq){
            throw "Missing waiting and playable spawns for $id"
        }
        for($n=0;$n -lt $spawns.Count;$n++){
            if($spawns[$n].value -ne $n+1){throw "Invalid life number for $id"}
        }
    }
    if($RelaySupport){
        $used=@($rows|Where-Object event -eq 'relay.support')
        if($used.Count -ne 2 -or ($used.actor -join ',') -ne ($voters -join ',') -or
           ($used.value -join ',') -ne '0,1' -or ($rows.event -contains 'relay.assist') -or
           [regex]::Matches($text,'RELAY support id=').Count -ne 2){
            throw 'Expected one successful cast per opposing player, with no cross-team assists'
        }
        $changed=@($rows|Where-Object {$_.event -eq 'relay.role' -and $_.actor -eq $voters[1] -and $_.seq -gt $used[1].seq})
        if($changed.Count -ne 1 -or $changed[0].value -ne 0 -or $changed[0].ms -ge $used[1].ms+14000 -or
           $changed[0].seq -ge $leaves[0].seq){throw 'Expected a return to Courier during cooldown'}
        $proof.Report.support=[ordered]@{casts=$used;swap=$changed[0]}
    }
    $markers=@($stage,$vote,$countdown,$live,'STATS session=','STATS finished','LogNet: Join succeeded:','UNetConnection::Close:','ROOM action id=','SALT trade id=')
    $counts=@(1,2,1,1,1,1,2,2,2,([int]($Mode -eq 'SALTRUN')*2))
    for($i=0;$i -lt $markers.Count;$i++){
        if([regex]::Matches($text,$markers[$i]).Count -ne $counts[$i]){throw "Unexpected marker count for $($markers[$i])"}
    }
    $elapsed=(Get-ConversionTime $text $live)-(Get-ConversionTime $text $countdown)
    if($elapsed.TotalMilliseconds -lt 2600 -or $elapsed.TotalMilliseconds -gt 4000){throw 'Unexpected countdown duration'}
    $proof.Report.countdownMs=$elapsed.TotalMilliseconds
    $play=$live
    if($Mode -eq 'SALTRUN'){
        $duration=(Get-ConversionTime $text $playable)-(Get-ConversionTime $text $buy)
        if($duration.TotalMilliseconds -lt 19800 -or $duration.TotalMilliseconds -gt 22000){throw 'Unexpected buy duration'}
        $proof.Report.buyMs=$duration.TotalMilliseconds
        $play=$playable
    }
    $begin=[regex]::Match($text,$play).Index
    $close=$text.IndexOf('UNetConnection::Close:')
    foreach($i in 0,1){
        $action=[regex]::Match($text,$actions[$i])
        if(!$action.Success -or $action.Index -le $begin -or $action.Index -ge $close){throw 'Missing live action before departure'}
        if($Mode -eq 'SALTRUN'){
            $trade=[regex]::Match($text,$trades[$i])
            if(!$trade.Success -or $trade.Index -le [regex]::Match($text,$buy).Index -or $trade.Index -ge $begin){throw 'Trade outside buy window'}
        }
    }
    $proof.Report.server=[ordered]@{session=$session;logSha256=(Get-FileHash -LiteralPath $serverLog).Hash
        streamSha256=(Get-FileHash -LiteralPath $files[0].FullName).Hash;events=$rows.Count
        markers=@($text -split '\r?\n'|Where-Object {$_ -match 'Game class is|FRONT |LOCATION |ROOM dedicated |ROOM action |RELAY support |SALT trade |FLOW server|STATS (session|finished)'})
        timeline=@($rows|Select-Object seq,ms,event,actor,value)}
}

$PackageRoot=(Resolve-Path -LiteralPath $PackageRoot).Path
if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'Loopback UDP 7777 is occupied'}
if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777){throw 'A QA container is already present'}
$proof=New-ShippingProof $PackageRoot Conversion -InstallPair:$InstallPair
$proof.Report.snapshot=$Snapshot
$proof.Report.archive=$ArchiveName
$proof.Report.image="modarena-server:$ImageTag"
$proof.Report.options=[ordered]@{mode=$Mode;arena=$Arena;profile=$Profile;goal=$Goal;switches=$Switches}
$container="modarena-local-7777-$ImageTag"
$stopFile="$($proof.Dir)\stop.txt"
$serverLog="$($proof.Dir)\Server.log"
$job=$null
# Conduit geometry sets the final layout after the initial FRONT line.
$stage="FRONT stage=Room mode=$($spec.playlist) arena=\w+ goal=$Goal bits=$Switches\b"
$vote='ROOM dedicated ready id=(\d+) value=1\b'
$countdown='ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1\b'
$live="FRONT live $($spec.playlist) players=2 opponents=0\b"
$buy='(?i)FLOW server phase=Buy cause=StartGame serial=2 seconds=20\b'
$playable='(?i)FLOW server phase=Live cause=Timeout serial=3 seconds=80\b'
try{
    $job=Start-ThreadJob -ArgumentList $PSScriptRoot,$PackageRoot,$Snapshot,$ArchiveName,$stopFile,$serverLog,$ImageTag,$Mode,$Arena,$Profile,$Goal,$Switches -ScriptBlock {
        param($tools,$package,$snapshot,$archive,$stop,$server,$tag,$mode,$arena,$profile,$goal,$bits)
        $ErrorActionPreference='Stop'
        & "$tools\DockerArena.ps1" -Step Play -Port 7777 -Mode $mode -Arena $arena -Profile $profile -Goal $goal -Switches $bits `
            -Snapshot $snapshot -ArchiveName $archive -PackageRoot $package -ImageTag $tag -StopFile $stop -ServerLog $server
    }
    try{
        $until=(Get-Date).AddSeconds(100)
        while(!($job.Output -match 'Windows UDP 127\.0\.0\.1:7777 to ModArenaDocker 127\.0\.0\.1:7777')){
            if($job.State -notin 'Running','NotStarted' -or (Get-Date) -gt $until){throw 'Loopback server did not start'}
            Start-Sleep -Milliseconds 400
        }
        $room=Wait-ConversionMarker $stage
        if($room -notmatch "Game class is '$($spec.class)'" -or $room -notmatch "LOCATION $Arena practice=0\b" -or
           $room -notmatch 'STATS session=([0-9a-fA-F]{32})\b'){throw 'Unexpected class, arena or missing server stream'}
        $session=$Matches[1]
        $first=Start-ShippingClient $proof First
        $second=Start-ShippingClient $proof Second
        $players=@($first,$second)
        foreach($i in 0,1){
            $client=$players[$i]
            Assert-ConversionLink $client $false
            Send-ShippingKeys $proof $client J,Enter
            $null=Wait-ConversionMarker 'LogNet: Join succeeded:' ($i+1)
            Wait-ShippingStep $proof 1400
            Assert-ConversionLink $client $true
        }
        if($first.Report.playPort -eq $second.Report.playPort -or $first.UI.Game.Id -eq $second.UI.Game.Id){
            throw 'Expected two separate clients and two sockets'
        }
        if((Read-ConversionLog) -match 'ROOM dedicated (ready|countdown)|FRONT live|FLOW server'){throw 'Unexpected automatic start'}
        Send-ShippingKeys $proof $first Enter
        $null=Wait-ConversionMarker $vote
        Wait-ShippingStep $proof 3500
        if((Read-ConversionLog) -match 'ROOM dedicated countdown|FRONT live|FLOW server'){throw 'One vote started the game'}
        Send-ShippingKeys $proof $second Enter
        $ready=Wait-ConversionMarker $countdown
        $voters=@([regex]::Matches($ready,$vote)|ForEach-Object {[int]$_.Groups[1].Value})
        if($voters.Count -ne 2 -or $voters[0] -eq $voters[1]){throw 'Missing two unique votes'}
        $proof.Report.voters=$voters
        $null=Wait-ConversionMarker $live
        Wait-ShippingStep $proof 1400
        if($Mode -eq 'SALTRUN'){
            $null=Wait-ConversionMarker $buy
            $trades=@("SALT trade id=$($voters[0]) kit=1 credits=2\b","SALT trade id=$($voters[1]) kit=2 credits=0\b")
            foreach($i in 0,1){
                Send-ConversionKey $players[$i] ($i+2)
                $null=Wait-ConversionMarker $trades[$i]
            }
            $null=Wait-ConversionMarker $playable
            Wait-ShippingStep $proof 1300
        }elseif($Mode -eq 'RELAY'){
            # First stays Courier. Second requests Warden at the home spawn.
            Send-ConversionKey $second 2
        }
        foreach($client in $players){Assert-ConversionLink $client $true}
        $actions=foreach($i in 0,1){"ROOM action id=$($voters[$i]) pack=$($spec.pack) kit=$($spec.kits[$i])\b"}
        # A short input can span no client tick on a cold start. Only retry
        # an unacknowledged participant. A different kit is always a failure.
        foreach($i in 0,1){
            $client=$players[$i]
            for($attempt=1;$attempt -le 3;$attempt++){
                $proof.Report.keys+="$($client.Name) primary"
                $client.UI.Primary($true)
                try{Start-Sleep -Milliseconds 125}finally{$client.UI.Primary($false)}
                Wait-ShippingStep $proof 950
                $observed=Read-ConversionLog
                if($observed -match $actions[$i]){break}
                if($observed -match "ROOM action id=$($voters[$i]) "){throw "Wrong kit for $($client.Name)"}
                if($attempt -eq 3){throw "Missing primary action for $($client.Name)"}
                Assert-ConversionLink $client $true
            }
        }
        if($RelaySupport){
            foreach($i in 0,1){
                Send-ConversionKey $players[$i] E
                $null=Wait-ConversionMarker "RELAY support id=$($voters[$i]) role=$i allies=0\b"
            }
            # Switch back to Courier at the same spawn. A second request
            # during the shared cooldown must not yield another effect.
            Send-ConversionKey $second 1
            Wait-ShippingStep $proof 800
            Send-ConversionKey $second E
            Wait-ShippingStep $proof 1100
            if([regex]::Matches((Read-ConversionLog),'RELAY support id=').Count -ne 2){
                throw 'Unexpected extra support cast after changing roles'
            }
        }
        foreach($i in 0,1){
            $client=$players[$i]
            Assert-ConversionLink $client $true
            # Escape opens the in-match menu on Resume. Wrap past Quit to Leave.
            Send-ShippingKeys $proof $client Escape,Up,Up,Enter
            $null=Wait-ConversionMarker 'UNetConnection::Close:' ($i+1)
            Wait-ShippingStep $proof 1800
            Assert-ConversionLink $client $false
            Exit-ShippingSetup $proof $client
            if(Get-ChildItem -LiteralPath $client.Dir -Recurse -File -Filter '*.jsonl'){throw 'Unexpected client-side match'}
        }
    }finally{
        [IO.File]::WriteAllText($stopFile,'stop')
        $null=Wait-Job -Job $job -Timeout 100
        if($job.State -in 'NotStarted','Running'){throw "QA server did not stop. Review $($proof.Dir)"}
        try{Receive-Job -Job $job|Set-Content -LiteralPath "$($proof.Dir)\Bridge.log"}
        finally{Remove-Job -Job $job}
    }
    if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777){throw 'QA container is still present'}
    if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'UDP bridge did not exit'}
    Confirm-ConversionHistory
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
"PASS Shipping $Mode on $Arena, two unique voters used their live kits and exited cleanly. Report $($proof.Dir)\report.json"
