#requires -Version 7.4
# Two clean, isolated Shipping installs. No travel URL, dedicated server or
# LAN flags. The listen host owns the only authoritative telemetry stream.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [switch]$InstallPair=$true,
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun
)
$ErrorActionPreference='Stop'

function Confirm-HostedBuild([string]$Root){
    if((Get-Content -LiteralPath "$Root\configuration.txt" -Raw).Trim() -cne 'Shipping'){throw 'Expected Windows Shipping'}
    $snapshot=Get-Content -LiteralPath "$Root\arena-snapshot.txt"
    $features=@{
        'Core\ArenaGameState.h'='UPROPERTY(Replicated) bool bRunnerDeathmatch=false;'
        'ArenaRunner.cpp'='DOREPLIFETIME(AArenaState,bRunnerDeathmatch)'
        'ArenaTeamBots.cpp'='Match->bRunnerDeathmatch && HostedDeathmatch(*this)'
        'Foundry.cpp'='Match->bRunnerDeathmatch=ArenaTeams::HostedDeathmatch(*this)'
        'ArenaInstance.cpp'='TEXT("127.0.0.1:%d?ArenaRulesHash=%s")'
    }
    foreach($name in $features.Keys){
        $rel="Project\Source\ModArena\$name"
        if("$((Get-FileHash -LiteralPath "$Root\$rel").Hash) $rel" -cnotin $snapshot -or
           !(Select-String -LiteralPath "$Root\$rel" -SimpleMatch $features[$name] -Quiet)){
            throw "Expected a verified Shipping snapshot with hosted Deathmatch runners. Check $name."
        }
    }
    (Get-FileHash -LiteralPath "$Root\arena-snapshot.txt").Hash
}

function Confirm-HostedStream($Rows,[int]$BeforeLeave){
    if($BeforeLeave -lt 20 -or $BeforeLeave -ge $Rows.Count-2){throw 'No live evidence before guest menu input'}
    $a=[int]$Rows[3].actor
    $b=[int]$Rows[5].actor
    if($a -lt 0 -or $a -ge 10001 -or $b -lt 0 -or $b -ge 10001 -or $a -eq $b){throw 'Missing two human IDs'}
    $start=@(
        'round.open/-1/0','mod.active/-1/30','rules.switches/-1/0',
        "participant.join/$a/-1","participant.spawn/$a/1","participant.join/$b/-1","participant.spawn/$b/1",
        "participant.spawn/$a/2","participant.spawn/$b/2"
    )
    $bots=10001..10004
    foreach($bot in $bots){$start+="participant.join/$bot/-1","participant.spawn/$bot/1"}
    $actors=@($a,$b)+$bots
    $uses=@{}
    $points=@{}
    $deaths=@{}
    $lives=@{}
    $scores=@()
    $departures=@()
    $continued=$false
    $ms=0
    for($i=0;$i -lt $Rows.Count;++$i){
        $e=$Rows[$i]
        $id=[int]$e.actor
        if($e.seq -ne $i+1 -or $e.version -ne 1 -or $e.session -cne $Rows[0].session -or
           $e.profile -cne 'FOUNDRY' -or $e.map -cne 'Foundry' -or $e.ms -lt $ms -or
           ($i -lt 9 -and $e.ms -ne 0) -or ($i -ge 9 -and $e.ms -le 0) -or
           ($id -ne -1 -and ($id -notin $actors -or $id -in $departures))){throw "Invalid event at $($i+1)"}
        $ms=$e.ms
        if($i -lt $start.Count){
            if("$($e.event)/$id/$($e.value)" -cne $start[$i]){throw "Expected $($start[$i]) at $($i+1)"}
            if($e.event -eq 'participant.spawn'){$lives[$id]=$e.value}
            continue
        }
        if($i -eq $Rows.Count-1){
            if($e.event -ne 'round.close' -or $id -ne -1 -or $e.ms -ne $Rows[-2].ms){throw 'Expected a clean room close'}
            continue
        }
        if($id -eq -1){throw 'Unattributed room action'}
        switch($e.event){
            'participant.leave' {
                if($e.seq -le $BeforeLeave){throw 'A player disconnected before leaving via the menu'}
                $departures+=$id
            }
            'participant.spawn' {
                if($e.value -ne $lives[$id]+1){throw "Duplicate life for $id"}
                $lives[$id]=$e.value
            }
            'gear.use' {
                if($e.value -notin 0..8){throw 'Invalid action slot'}
                if($e.seq -le $BeforeLeave){$uses[$id]=1+$uses[$id]}
                if($departures.Count -eq 1 -and $id -in $bots){$continued=$true}
            }
            'score.deaths' {
                $deaths[$id]=1+$deaths[$id]
                if($e.value -ne $deaths[$id] -or $Rows[$i+1].event -ne 'score.frags'){throw 'Unpaired death'}
            }
            'score.frags' {
                $hit=$Rows[$i-2]
                $down=$Rows[$i-1]
                $points[$id]=1+$points[$id]
                if($hit.event -ne 'impact.damage' -or $hit.actor -ne $down.actor -or $hit.value -le 0 -or
                    $down.event -ne 'score.deaths' -or $down.actor -eq $id -or $hit.ms -ne $ms -or
                    $down.ms -ne $ms -or $e.value -ne $points[$id]){throw "Invalid point at $($e.seq)"}
                if($e.seq -le $BeforeLeave -and $id -in $bots){
                    if(!$uses[$id]){throw "No prior use by scoring rival $id"}
                    $scores+=[ordered]@{seq=$e.seq;ms=$ms;scorer=$id;victim=$down.actor;total=$e.value}
                }
            }
            default {
                if($e.event -notin 'impact.damage','impact.armor','pickup.gear','pickup.health','pickup.armor','movement.pad'){
                    throw "Unexpected $($e.event) at $($e.seq)"
                }
            }
        }
    }
    $active=@($bots|Where-Object {$uses[$_]})
    if(!$uses[$a] -or !$uses[$b] -or $active.Count -lt 2 -or
       !@($scores|Where-Object {$_.victim -in $bots}).Count -or
       !@($scores|Where-Object {$_.victim -in $a,$b}).Count){throw 'Expected human actions, rival vs rival and rival vs human points'}
    if(!$continued -or ($departures -join ',') -ne "$b,$a" -or $Rows[-2].event -ne 'participant.leave'){
        throw 'Expected guest departure, continued rival play and host closure'
    }
    [ordered]@{session=$Rows[0].session;events=$Rows.Count;hostId=$a;guestId=$b;firstUses=$uses[$a];secondUses=$uses[$b]
        rivals=$bots;active=$active;scores=$scores;beforeLeave=$BeforeLeave;departures=$departures;continued=$continued;closeMs=$ms}
}

function Read-HostedEvidence([string]$Dir,[int]$BeforeLeave){
    $files=@(Get-ChildItem -LiteralPath $Dir -Recurse -File -Filter '*.jsonl')
    if($files.Count -ne 1 -or !$files[0].FullName.StartsWith("$Dir\First\") -or $files[0].BaseName -cnotmatch '^[A-F0-9]{32}$'){
        throw 'Expected a single server stream on the listen host'
    }
    $rows=@(Get-Content -LiteralPath $files[0].FullName|ConvertFrom-Json)
    if($rows[0].session -cne $files[0].BaseName){throw 'Mismatched host session'}
    $result=Confirm-HostedStream $rows $BeforeLeave
    $result.streamSha256=(Get-FileHash -LiteralPath $files[0].FullName).Hash
    $result
}

function Assert-HostedLink($Client,[bool]$Connected){
    if(!$Client.UI.Find()){throw "$($Client.Name) window missing"}
    $udp=@(Get-NetUDPEndpoint|Where-Object OwningProcess -eq $Client.UI.Game.Id)
    if(!$Connected){
        if($udp.Count){throw "$($Client.Name) unexpected live socket"}
        return
    }
    if($udp.Count -ne 1 -or $udp[0].LocalAddress -ne '127.0.0.1' -or
        (($udp[0].LocalPort -eq 17866) -ne ($Client.Name -eq 'First')) -or
        ($Client.Report.playPort -and $Client.Report.playPort -ne $udp[0].LocalPort)){throw "Unexpected $($Client.Name) binding"}
    $Client.Report.playPort=$udp[0].LocalPort
}

function Wait-HostedStage([string]$Label,[scriptblock]$Test,[int]$Seconds=24){
    $deadline=(Get-Date).AddSeconds($Seconds)
    do{
        Wait-ShippingStep $proof 320
        foreach($c in $proof.Clients){
            if($c.UI.Game.HasExited -or @($c.Report.sockets|Where-Object {$_ -notmatch '^UDP 127\.0\.0\.1 \d+$'}).Count){
                throw "Unexpected exit or socket during $Label"
            }
        }
        $events=@(Get-ShippingStats $one)
        if('round.win' -in $events.event -or (Get-Date) -gt $deadline){
            throw "Unable to confirm $Label. Observed $($events.Count) host events."
        }
    }until((& $Test $events))
    Write-Host "$Label verified at event $($events.Count)"
    $events
}

function Confirm-HostedReport($Report){
    $obs=$Report.observations
    if($obs.Count -ne 2 -or $obs[0].client -ne 'First' -or $obs[1].client -ne 'Second' -or
       $obs[0].pid -eq $obs[1].pid -or $obs[0].playPort -ne 17866 -or $obs[1].playPort -in 0,17866 -or
       @($obs|Where-Object {!$_.normalExit -or $_.samples -lt 5 -or $_.sockets.Count -ne 1 -or
           $_.sockets[0] -ne "UDP 127.0.0.1 $($_.playPort)"}).Count){throw 'Expected separate loopback ports and normal game exits'}
    if($Report.installPair -and $obs[0].executable -eq $obs[1].executable){throw 'Duplicate installation'}
    if(($Report.keys -join '|') -cne ($expectedKeys -join '|')){throw 'Unexpected menu sequence'}
}

$snapshot=Confirm-HostedBuild $PackageRoot
# Starting on row zero, choose Foundry and raise the limit to 30. This
# leaves ample time to exercise both exits even during a fast match.
# Use the advertised host shortcut. The asset browser shares the last row.
$hostKeys='Down','Down','Left','Left','Down','Down','Left','H'
$joinKeys='J','Down','Enter'
$leaveKeys='Escape','Down','Down','Down','Enter'
$expectedKeys=@($hostKeys|ForEach-Object {"First $_"})+@($joinKeys|ForEach-Object {"Second $_"})+
    @('First Enter','Second Enter','First Enter','First primary','Second primary')+
    @($leaveKeys|ForEach-Object {"Second $_"})+@($leaveKeys|ForEach-Object {"First $_"})+
    @('Second Up','Second Enter (quit)','First Up','First Enter (quit)')
if($ReviewRun){
    $dir=Join-Path (Split-Path $PSScriptRoot -Parent) "Saved\ShippingHostedRivals\$ReviewRun"
    $report=Get-Content -LiteralPath "$dir\report.json" -Raw|ConvertFrom-Json
    $exe="$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena-Win64-Shipping.exe"
    if($report.kind -ne 'HostedRivals' -or $report.snapshot -ne $snapshot -or $report.result -ne 'passed' -or
        $report.firewallEventIds.Count -or $report.sha256 -ne (Get-FileHash -LiteralPath $exe).Hash){throw 'Incompatible report'}
    Confirm-HostedReport $report
    $check=Read-HostedEvidence $dir $report.room.beforeLeave
    if(($check|ConvertTo-Json -Depth 6 -Compress) -cne ($report.room|ConvertTo-Json -Depth 6 -Compress)){throw 'Changed room evidence'}
}else{
    . "$PSScriptRoot\ShippingWindow.ps1"
    . "$PSScriptRoot\ShippingSolo.ps1"
    if(Get-NetUDPEndpoint | Where-Object LocalPort -eq 17866){throw 'Local game port 17866 is busy'}
    $proof=New-ShippingProof $PackageRoot HostedRivals -InstallPair:$InstallPair
    $dir=$proof.Dir
    try{
        if('-port=17866' -notin $proof.Options){throw 'Local port missing from launcher'}
        $proof.Report.snapshot=$snapshot
        $proof.Report.installPair=[bool]$InstallPair
        $one=Start-ShippingClient $proof First
        $two=Start-ShippingClient $proof Second
        foreach($c in $one,$two){
            Assert-HostedLink $c $false
            if(@(Get-ShippingStats $c).Count){throw 'Unexpected session before setup input'}
        }
        Send-ShippingKeys $proof $one $hostKeys
        $r=@(Wait-HostedStage 'host waiting room' {param($e) $e.Count -ge 5})
        if($r.Count -ne 5 -or $r[0].map -ne 'Foundry' -or $r[1].value -ne 30){throw 'Host setup mismatch'}
        Assert-HostedLink $one $true
        Send-ShippingKeys $proof $two $joinKeys
        $r=@(Wait-HostedStage 'guest join' {param($e) $e.Count -ge 7})
        Assert-HostedLink $two $true
        Wait-ShippingStep $proof 3000
        Send-ShippingKeys $proof $one Enter
        Wait-ShippingStep $proof 1100
        if(@(Get-ShippingStats $one).Count -ne 7){throw 'Match began before guest ready'}
        Send-ShippingKeys $proof $two Enter
        Wait-ShippingStep $proof 800
        Send-ShippingKeys $proof $one Enter
        $r=@(Wait-HostedStage 'live four-rival roster' {param($e) $e.Count -ge 17})
        $a=$r[3].actor
        $b=$r[5].actor
        if($r[16].actor -ne 10004 -or $r[16].event -ne 'participant.spawn'){throw 'Missing active four-runner cohort'}
        # Private window input only. Keep both players active through any early respawn.
        try{
            foreach($c in $one,$two){
                $proof.Report.keys+="$($c.Name) primary"
                $c.UI.Primary($true)
            }
            Wait-ShippingStep $proof 2550
        }finally{foreach($c in $one,$two){if(!$c.UI.Game.HasExited){$c.UI.Primary($false)}}}
        $r=@(Wait-HostedStage 'human actions and competing rivals' {
            param($e)
            $active=@($e|Where-Object event -eq 'gear.use')
            $victims=@(foreach($p in $e){
                if($p.event -eq 'score.frags' -and $p.actor -ge 10001){$e[$p.seq-2].actor}
            })
            $a -in $active.actor -and $b -in $active.actor -and ($a -in $victims -or $b -in $victims) -and
                @($victims|Where-Object {$_ -ge 10001}).Count -gt 0
        } 33)
        $before=$r.Count
        Assert-HostedLink $one $true
        Assert-HostedLink $two $true
        Send-ShippingKeys $proof $two $leaveKeys
        $null=Wait-HostedStage 'guest leave and continued rival action' {
            param($e)
            $leave=@($e|Where-Object event -eq 'participant.leave')
            $leave.Count -eq 1 -and $leave[0].actor -eq $b -and
                @($e|Where-Object {$_.seq -gt $leave[0].seq -and $_.event -eq 'gear.use' -and $_.actor -ge 10001}).Count -gt 0
        }
        Assert-HostedLink $one $true
        Send-ShippingKeys $proof $one $leaveKeys
        $null=Wait-HostedStage 'host closed room' {param($e) $e[-1].event -eq 'round.close'}
        Wait-ShippingStep $proof 4400
        foreach($c in $two,$one){
            Assert-HostedLink $c $false
            Exit-ShippingSetup $proof $c
        }
        $proof.Report.room=Read-HostedEvidence $dir $before
        Confirm-HostedReport $proof.Report
        if((Get-FileHash -LiteralPath $proof.Exe).Hash -ne $proof.Report.sha256){throw 'Package changed during play'}
        $proof.Report.result='passed'
    }finally{Close-ShippingProof $proof}
}
"PASS Shipping local listen game with two players, four rivals, guest departure and clean exits. Report $dir\report.json"
