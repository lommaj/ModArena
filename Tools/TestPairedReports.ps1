#requires -Version 7.4
# Recheck persisted evidence against the current staged files without game launches.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [switch]$FullMatrix,
    [switch]$RequireLifecycle,
    [switch]$RequireBindings,
    [switch]$RequireRelayRoster,
    [switch]$RequireReviewed,
    [switch]$RequireCatalogPack,
    [switch]$RequireArtPack,
    [switch]$RequireResourcePack,
    [switch]$RequireIntervalPack,
    [switch]$OvertimeOnly,
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]{1,22}\z')][string]$Snapshot,
    [Parameter(Mandatory)][ValidatePattern('^qa-[a-z0-9][a-z0-9-]{0,40}\z')][string]$ImageTag,
    [Parameter(Mandatory)][ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string[]]$Runs
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path $PSScriptRoot -Parent
. "$PSScriptRoot\ShippingWindow.ps1"
. "$PSScriptRoot\ShippingSolo.ps1"
. "$PSScriptRoot\ShippingObjectives.ps1"
. "$PSScriptRoot\ShippingSaltRoute.ps1"
. "$PSScriptRoot\ShippingRoomHistory.ps1"
. "$PSScriptRoot\ShippingRosterAudit.ps1"
. "$PSScriptRoot\ShippingReviewed.ps1"
. "$PSScriptRoot\ShippingControls.ps1"
if($RequireBindings -and $OvertimeOnly){throw 'Mixed controls require a full deathmatch.'}
if($OvertimeOnly){
    if($FullMatrix -or $RequireReviewed -or $RequireCatalogPack -or $RequireArtPack -or $RequireResourcePack -or $RequireIntervalPack -or $RequireRelayRoster -or $RequireLifecycle){
        throw 'Check the seven-round series separately from the two-winner matrix.'
    }
    . "$PSScriptRoot\ShippingOvertimeAudit.ps1"
}
$PackageRoot=(Get-Item -LiteralPath $PackageRoot).FullName
& "$PSScriptRoot\TestPartyPair.ps1" -PackageRoot $PackageRoot -ServerRoot "D:\MA\Linux59\$Snapshot" -CheckArchive|Out-Host
$exes=@{}
foreach($seat in 'First','Second'){$exes[$seat]=Test-ShippingInstall $PackageRoot $seat}
$exes.Third="$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena-Win64-Shipping.exe"
$sha=(Get-FileHash -LiteralPath $exes.Third).Hash
$sessions=[Collections.Generic.HashSet[string]]::new()
$played=[Collections.Generic.HashSet[string]]::new()
$rosterRuns=0
$reviewedRuns=0
$catalogRuns=0
$artRuns=0
$resourceRuns=0
$intervalRuns=0
$bindingRuns=0
foreach($run in $Runs){
    $path=@('Room','Conversion'|ForEach-Object {"$root\Saved\Shipping$_\$run"}|Where-Object {Test-Path -LiteralPath "$_\report.json"})
    if($path.Count -ne 1){throw "Missing or ambiguous report $run"}
    $dir=$path[0]
    $r=Get-Content -LiteralPath "$dir\report.json" -Raw|ConvertFrom-Json
    if($r.result -ne 'passed' -or $r.sha256 -cne $sha -or $r.snapshot -cne $Snapshot -or
       $r.image -cne "modarena-server:$ImageTag" -or $r.firewallEventIds.Count -or
       $r.server.logSha256 -ne (Get-FileHash -LiteralPath "$dir\Server.log").Hash){throw "Unverified pair or server history in $run"}
    if($r.observations.Count -notin 2,3 -or ($r.observations.client -join ',') -notin 'First,Second','First,Second,Third' -or
       @($r.observations.pid|Sort-Object -Unique).Count -ne $r.observations.Count){throw "Client list error $run"}
    foreach($o in $r.observations){
        if($o.executable -ne $exes[$o.client] -or !$o.normalExit -or !$o.sockets.Count -or
           ($o.sockets|Where-Object {$_ -notmatch '^UDP 127\.0\.0\.1 [0-9]+$'})){throw "Invalid installation or socket in $run"}
    }
    if($OvertimeOnly){
        $audit=Get-Content -LiteralPath "$dir\report.json" -Raw|ConvertFrom-Json -AsHashtable
        if($r.kind -ne 'Room' -or $r.mode -ne 'SALTRUN' -or $r.observations.Count -ne 2 -or
           $r.rounds.Count -ne 1 -or !$audit['overtime'] -or !$audit['armor'] -or
           ($r.observations|Where-Object samples -lt 5)){
            throw "Expected one verified seven-round series in $run"
        }
        Confirm-ShippingOvertime $audit $dir
        foreach($key in 'server','overtime','finalRoom'){
            $actual=$audit[$key]|ConvertTo-Json -Compress -Depth 10
            $saved=$r.$key|ConvertTo-Json -Compress -Depth 10
            if($actual -cne $saved){throw "Saved $key differs from the match in $run"}
        }
        foreach($stream in $audit.server.sessions){
            if(!$sessions.Add($stream.session)){throw "Duplicate overtime session in $run"}
        }
        [pscustomobject]@{Run=$run;Mode='SALTRUN';Arena='Saltworks';Clients=2;Sessions=$r.server.sessions.Count
            Events=$r.server.events;Samples=($r.observations.samples|Measure-Object -Sum).Sum}
        continue
    }
    if($r.kind -eq 'Room'){
        $mode=$r.server.mode
        # Replay the score rules from the archived server files, not just
        # the summary counters. The earliest reports used victimId throughout.
        $audit=Get-Content -LiteralPath "$dir\report.json" -Raw|ConvertFrom-Json -AsHashtable
        if(!$audit.Contains('arena')){$audit.arena='Foundry'}
        if(!$audit.Contains('replacement')){$audit.replacement=$null}
        $transfers=$mode -eq 'SALTRUN' -and (Test-ShippingSaltTransfers $PackageRoot)
        if([bool]$audit['saltTransfers'] -ne $transfers -or ($transfers -and !$audit['armor'])){
            throw "Salt Run test coverage differs from the frozen package in $run"
        }
        foreach($round in $audit.rounds){
            if(!$round.Contains('opponentId')){$round.opponentId=$round.victimId}
            if([bool]$round['saltTransfers'] -ne $transfers){throw "Missing or incompatible Salt Run transfer checks in $run"}
        }
        Confirm-ShippingHistory $audit $dir $ImageTag $mode
        if($audit['rebindFirst'] -or ($RequireBindings -and $mode -eq 'DM' -and !$audit['reviewed'])){
            Confirm-ShippingRoomControls $audit $dir
            ++$bindingRuns
        }
        $reviewed=[bool]$audit['reviewed']
        if($reviewed){
            Confirm-ShippingReviewed $audit $dir
            if($audit.reviewed.profile -ceq 'Community_CrestDuel'){++$catalogRuns}
            elseif($audit.reviewed.profile -ceq 'Community_GlyphDuel'){++$artRuns}
            elseif($audit.reviewed.profile -ceq 'Community_CadenceDuel'){++$intervalRuns}
            elseif($audit.reviewed.profile -ceq 'Community_TempoDuel'){++$resourceRuns}
            else{++$reviewedRuns}
        }
        if($transfers){Confirm-ShippingSaltKeys $audit}
        # Old Relay runs used only Courier. Require explicit evidence for
        # roster runs, even if a saved summary lost the opt-in field.
        if($audit['relayRoster'] -or ($mode -eq 'RELAY' -and ($RequireRelayRoster -or
           ($audit['keys']|Where-Object {$_ -match ' role\b'}) -or
           ($audit.server.sessions.timeline|Where-Object {$_.event -eq 'relay.role' -and $_.ms -gt 0})))){
            Confirm-ShippingRosterHistory $audit
            ++$rosterRuns
        }
        $map=$audit.server.arena
        foreach($i in 0,1){
            if($audit.rounds[$i].countdownMs -ne $r.rounds[$i].countdownMs -or $audit.rounds[$i].resultsMs -ne $r.rounds[$i].resultsMs){
                throw "Stored clock disagrees with server timestamps for $run"
            }
            if($transfers){
                $checked=$audit.rounds[$i]
                $saved=$r.rounds[$i]
                if(($checked.saltEconomy|ConvertTo-Json -Depth 5 -Compress) -cne ($saved.saltEconomy|ConvertTo-Json -Depth 5 -Compress) -or
                   ($checked.saltRounds.dropKit -join ',') -ne ($saved.saltRounds.dropKit -join ',') -or
                   ($checked.saltRounds.dropSeq -join ',') -ne ($saved.saltRounds.dropSeq -join ',')){
                    throw "Salt Run purchase or death evidence differs from the server in $run"
                }
            }
        }
        if($RequireLifecycle -and !$reviewed){
            if(!$audit.Contains('baseReturn') -or !$audit.baseReturn){throw "Missing return to solo play in $run"}
            $route=($r.keys|Where-Object {$_ -like 'First *'}|Select-Object -Last 8) -join ','
            if($route -cne 'First Escape,First Enter,First Escape,First Down,First Down,First Enter,First Up,First Enter (quit)'){
                throw "Unexpected return or exit controls in $run"
            }
            if($mode -in 'DM','TDM'){
                if(!$audit.replacement -or $r.observations.Count -ne 3 -or
                   $r.replacement.retryPid -ne $r.observations[2].pid -or
                   $r.replacement.retryWindow -ne $r.observations[2].hwnd -or
                   $r.replacement.admittedId -ne $audit.replacement.admittedId -or
                   $r.replacement.departedId -ne $audit.replacement.departedId -or
                   @($r.keys|Where-Object {$_ -ceq 'Third J'}).Count -ne 2){
                    throw "Missing full-room recovery in the original guest process in $run"
                }
            }
        }
        if($audit.Contains('baseReturn')){
            $back=$r.baseReturn
            $solo=@(Get-ChildItem -LiteralPath "$dir\First" -Recurse -File -Filter '*.jsonl')
            if($solo.Count -ne 1 -or (Get-FileHash -LiteralPath $solo[0].FullName).Hash -cne $back.streamSha256){
                throw "Changed post-match session in $run"
            }
            $baseEvents=@(Get-Content -LiteralPath $solo[0].FullName|ConvertFrom-Json)
            $bot=$baseEvents|Where-Object event -eq score.frags|Select-Object -First 1
            if($RequireLifecycle -or $reviewed){
                $joins=@(Confirm-ShippingSoloRoster $PackageRoot $baseEvents $bot)
                $leaves=@($baseEvents|Where-Object event -eq participant.leave)
                $switches=@($baseEvents|Where-Object event -eq rules.switches)
                $profiles=@($baseEvents|Where-Object event -eq mod.active)
                $seq=0
                $lastMs=0
                foreach($event in $baseEvents){
                    if($event.seq -ne (++$seq) -or $event.ms -lt $lastMs){throw "Out-of-order solo events in $run"}
                    $lastMs=$event.ms
                }
                if($joins.Count -ne 1 -or $leaves.Count -ne 1 -or $joins[0].actor -ne $leaves[0].actor -or
                   !$bot -or $joins[0].seq -ge $bot.seq -or $leaves[0].seq -le $bot.seq -or $bot.value -ne 1 -or
                   $switches.Count -ne 1 -or $switches[0].value -ne 0 -or $profiles.Count -ne 1 -or $profiles[0].value -ne 12){
                    throw "Missing base rules, clean player lifecycle or first bot point in $run"
                }
            }
            if($baseEvents.Count -ne $back.events -or $baseEvents[0].event -ne 'round.open' -or
               $baseEvents[-1].event -ne 'round.close' -or $baseEvents[-1].ms -ne $back.leaveMs -or
               !$bot -or $bot.actor -lt 10001 -or $bot.ms -ne $back.botScoreMs -or !$sessions.Add($back.session) -or
               ($baseEvents|Where-Object {$_.session -cne $back.session -or $_.map -cne 'PumpHouse' -or
                   $_.profile -cne 'FOUNDRY' -or $_.event -match '^(?:salt\.|relay\.|score\.team$)'})){
                throw "Invalid return to Pump House in $run"
            }
        }
        $runKey=if($reviewed){"$mode/$map/$($audit.reviewed.profile)"}else{"$mode/$map"}
        if(!$played.Add($runKey) -and $RequireLifecycle){throw "Duplicate full room $runKey"}
        if($audit.mode -cne $mode -or $audit.server.goal -ne $r.server.goal -or
           ($audit.server.sessions.session -join ',') -cne ($r.server.sessions.session -join ',') -or
           $audit.finalRoom -cne $r.finalRoom){throw "Changed room history in $run"}
        $streams=$r.server.sessions
        if($r.actorChannelFailures -or $streams.Count -ne 3 -or $r.rounds.Count -ne 2 -or
           $r.rounds[0].winner -eq $r.rounds[1].winner){throw "Expected two clean rounds with different winners in $run"}
    }else{
        if($RequireLifecycle){throw "Expected a full room with a solo return in $run"}
        $mode=$r.options.mode
        $map=$r.options.arena
        $streams=@($r.server)
        if($mode -eq 'RELAY' -and ($r.support.casts.Count -ne 2 -or $r.support.swap.value -ne 0)){throw "Support evidence missing in $run"}
    }
    $total=0
    foreach($s in $streams){
        if($s.session -cnotmatch '^[A-F0-9]{32}$' -or !$sessions.Add($s.session)){throw "Repeated or invalid session $run"}
        $file="$dir\Server.stats\$($s.session).jsonl"
        if((Get-FileHash -LiteralPath $file).Hash -ne $s.streamSha256){throw "Changed stream $file"}
        $rows=@(Get-Content -LiteralPath $file|ConvertFrom-Json)
        if($rows.Count -ne $s.timeline.Count -or $rows[0].event -ne 'round.open' -or $rows[-1].event -ne 'round.close'){throw "Incomplete stream $file"}
        foreach($entry in $rows){
            $saved=$s.timeline[$entry.seq-1]
            if($entry.session -cne $s.session -or $entry.map -cne $map -or $entry.seq -ne $saved.seq -or
               $entry.event -cne $saved.event -or $entry.actor -ne $saved.actor -or
               $entry.value -ne $saved.value -or $entry.ms -ne $saved.ms){throw "Event mismatch in $file"}
        }
        $total+=$rows.Count
    }
    if($total -ne $r.server.events){throw "Event count mismatch in $run"}
    [pscustomobject]@{Run=$run;Mode=$mode;Arena=$map;Clients=$r.observations.Count;Sessions=$streams.Count;Events=$total
        Samples=($r.observations.samples|Measure-Object -Sum).Sum}
}

if($RequireRelayRoster -and !$rosterRuns){throw 'No Relay roster evidence in the requested runs'}
if($RequireBindings -and !$bindingRuns){throw 'No mixed-control deathmatch evidence in the requested runs'}
if($RequireReviewed -and !$reviewedRuns){throw 'No reviewed profile evidence in the requested runs'}
if($RequireIntervalPack -and !$intervalRuns){throw 'No reviewed CadenceDuel evidence in the requested runs'}
if($RequireResourcePack -and !$resourceRuns){throw 'No reviewed TempoDuel evidence in the requested runs'}
if($RequireArtPack -and !$artRuns){throw 'No reviewed GlyphDuel evidence in the requested runs'}
if($RequireCatalogPack -and !$catalogRuns){throw 'No reviewed CrestDuel evidence in the requested runs'}
if($FullMatrix){
    $required='DM/Foundry','TDM/Foundry','CTF/Foundry','INSTAGIB/Foundry','FREEZE/Foundry','INSTAFREEZE/Foundry',
        'RELAY/Sunlock','RELAY/Cableworks','SURGE/Conduit','SALTRUN/Saltworks'
    if(Test-Path -LiteralPath "$PackageRoot\Project\Source\ModArena\Conversion\CircuitMode.h"){$required+='CIRCUIT/Foundry'}
    $missing=@($required|Where-Object {!$played.Contains($_)})
    if($missing.Count){throw "Missing two-winner runs from this snapshot for $($missing -join ', ')"}
    Write-Host "Verified both winners in all $($required.Count) required room runs."
}
