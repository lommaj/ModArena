#requires -Version 7.4
# Two separate Windows Shipping profiles. Only menu keys reach the private game windows.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [switch]$InstallPair,
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun
)
$ErrorActionPreference='Stop'

function Confirm-RivalsPackage([string]$Root){
    if((Get-Content -LiteralPath "$Root\configuration.txt" -Raw).Trim() -cne 'Shipping'){throw 'Expected a Shipping package'}
    $manifest=Get-Content -LiteralPath "$Root\arena-snapshot.txt"
    $features=@{
        'ArenaInstance.h'='int32 SoloRivals=4;'
        'ArenaLobbyUI.cpp'='Add(SoloBots,TEXT("Solo opponents")'
        'ArenaLobby.cpp'='FMath::Clamp(G->SoloRivals,0,ArenaTeams::MaxBots)'
        'ArenaTeamBots.cpp'='bool SoloDeathmatch('
    }
    foreach($name in $features.Keys){
        $rel="Project\Source\ModArena\$name"
        $path=Join-Path $Root $rel
        if("$((Get-FileHash -LiteralPath $path).Hash) $rel" -cnotin $manifest -or
           !(Select-String -LiteralPath $path -SimpleMatch $features[$name] -Quiet)){
            throw "Expected the Rivals Shipping build with the standalone selector. Check $name in the frozen project."
        }
    }
    (Get-FileHash -LiteralPath "$Root\arena-snapshot.txt").Hash
}

function Confirm-SoloStream($Rows,[int]$Count,[int]$BeforeLeave){
    if($BeforeLeave -lt 5 -or $BeforeLeave -gt $Rows.Count-2 -or $Rows[0].event -ne 'round.open' -or
       $Rows[0].ms -ne 0 -or $Rows[0].session -notmatch '^[a-f0-9]{32}$' -or
       $Rows[1].event -ne 'mod.active' -or $Rows[1].value -ne 12 -or
       $Rows[2].event -ne 'rules.switches' -or $Rows[2].value -ne 0){throw 'Expected the default Pump House match after setup'}
    $joins=@($Rows|Where-Object event -eq 'participant.join')
    $human=@($joins|Where-Object {$_.actor -ge 0 -and $_.actor -lt 10001})
    $bots=@($joins|Where-Object actor -eq 10001)
    if($joins.Count -ne 1+$Count -or $human.Count -ne 1 -or $bots.Count -ne $Count -or
       @($joins|Where-Object {$_.value -ne -1 -or $_.seq -gt $BeforeLeave}).Count){throw 'Expected neutral participants and the selected number of rivals'}
    $local=$human[0].actor
    $actors=@($joins.actor)
    $seq=0; $ms=0; $frags=0; $first=$null
    foreach($e in $Rows){
        if($e.seq -ne (++$seq) -or $e.ms -lt $ms -or $e.session -cne $Rows[0].session -or
           $e.profile -cne 'FOUNDRY' -or $e.map -cne 'PumpHouse' -or $e.version -ne 1 -or
           ($e.actor -ne -1 -and $e.actor -notin $actors)){throw "Unexpected event at $seq"}
        $ms=$e.ms
        if($seq -le 3){continue}
        if($e.event -eq 'round.close' -and $seq -eq $Rows.Count){continue}
        if($e.event -eq 'participant.leave' -and $seq -eq $Rows.Count-1 -and $e.actor -eq $local){continue}
        if($e.event -in 'participant.join','participant.spawn'){continue}
        if(!$Count){throw "Unexpected $($e.event) in empty arena"}
        if($e.event -eq 'score.frags'){
            $death=$Rows[$seq-2]; $hit=$Rows[$seq-3]
            if($e.actor -ne 10001 -or $e.value -ne (++$frags) -or $e.ms -lt 1000 -or
               $death.event -ne 'score.deaths' -or $death.actor -ne $local -or $death.value -ne $frags -or
               $hit.event -ne 'impact.damage' -or $hit.actor -ne $local -or $hit.ms -ne $e.ms -or $death.ms -ne $e.ms){
                throw "Unmatched duel point at $seq"
            }
            if(!$first){$first=$e}
        }elseif($e.event -notin 'gear.use','pickup.gear','pickup.health','pickup.armor','movement.pad','impact.damage','score.deaths'){
            throw "Unexpected duel event $($e.event)"
        }
    }
    if($Rows[-2].event -ne 'participant.leave' -or $Rows[-2].actor -ne $local -or $Rows[-1].event -ne 'round.close' -or
        $Rows[-2].ms -ne $Rows[-1].ms){throw 'No local leave followed by clean session close'}
    foreach($entry in $joins){
        $spawn=$Rows[$entry.seq]
        if($spawn.event -ne 'participant.spawn' -or $spawn.actor -ne $entry.actor -or $spawn.value -ne 1 -or
           $spawn.seq -gt $BeforeLeave){throw 'Missing fresh first life'}
    }
    if($Count){
        if(!$first -or $first.seq -gt $BeforeLeave -or $first.seq -le $bots[0].seq -or
           @($Rows|Where-Object event -eq 'score.deaths').Count -ne $frags -or
           !@($Rows|Where-Object {$_.event -eq 'gear.use' -and $_.actor -eq 10001 -and $_.seq -lt $first.seq}).Count){
            throw 'Missing genuine bot action and point before leave input'
        }
    }elseif($ms -lt 5000 -or $Rows.Count -ne 7){throw 'Expected one idle local life and at least five live seconds without rivals'}
    [ordered]@{opponents=$Count;player=$local;participants=$actors;botScoreMs=$first.ms;points=$frags
        leaveMs=$ms;session=$Rows[0].session;events=$Rows.Count;beforeLeave=$BeforeLeave}
}

function Invoke-SoloSelection($Proof,[string]$Name,[int]$Count){
    $client=Start-ShippingClient $Proof $Name
    if(@(Get-ShippingStats $client).Count){throw 'Match began before input'}
    # DM setup row 6 is Gameplay switches. Row 4 on that page cycles 4..0.
    $keys=@('Down')*6+@('Enter')+@('Down')*4+@('Left')*(4-$Count)+@('Escape')
    Send-ShippingKeys $Proof $client $keys
    if(@(Get-ShippingStats $client).Count){throw 'Changing opponent count started a game'}
    Send-ShippingKeys $Proof $client Enter
    $deadline=(Get-Date).AddSeconds(36)
    do{
        Wait-ShippingStep $Proof 430
        $rows=@(Get-ShippingStats $client)
        if($client.UI.Game.HasExited -or (Get-Date) -gt $deadline){throw "No live game for $Name"}
    }until(($Count -eq 1 -and 'score.frags' -in $rows.event) -or ($Count -eq 0 -and 'participant.spawn' -in $rows.event))
    if(!$Count){
        # Empty games have no periodic gameplay events. Allow for the three
        # second warmup, then independently verify the outgoing live clock.
        Wait-ShippingStep $Proof 9500
        $rows=@(Get-ShippingStats $client)
    }
    if('round.close' -in $rows.event -or 'round.win' -in $rows.event -or 'participant.leave' -in $rows.event){
        throw 'Session ended before leaving through the pause menu'
    }
    $before=$rows.Count
    Send-ShippingKeys $Proof $client Escape,Down,Down,Enter
    $deadline=(Get-Date).AddSeconds(16)
    do{
        Wait-ShippingStep $Proof 420
        $rows=@(Get-ShippingStats $client)
        if($client.UI.Game.HasExited -or (Get-Date) -gt $deadline){throw "No return to setup for $Name"}
    }until($rows[-1].event -eq 'round.close')
    Wait-ShippingStep $Proof 4300
    Exit-ShippingSetup $Proof $client
    $file=@(Get-ChildItem -LiteralPath $client.Dir -File -Recurse -Filter '*.jsonl')
    if($file.Count -ne 1){throw 'Unexpected extra match after return to setup'}
    $final=@(Get-Content -LiteralPath $file[0].FullName|ConvertFrom-Json)
    $receipt=Confirm-SoloStream $final $Count $before
    if($final.Count -ne $rows.Count -or $receipt.session -cne $file[0].BaseName){throw 'Changed session after leaving'}
    $receipt.client=$Name
    $receipt.streamSha256=(Get-FileHash -LiteralPath $file[0].FullName).Hash
    $Proof.Report.matches+=$receipt
    if($client.Report.sockets.Count){throw 'Unexpected listener during solo play'}
    Write-Host "$Name verified $Count opponents, $($receipt.points) points and $($receipt.leaveMs) ms of live play"
}

$snapshot=Confirm-RivalsPackage $PackageRoot
if($ReviewRun){
    $dir=Join-Path (Split-Path $PSScriptRoot -Parent) "Saved\ShippingSoloRivals\$ReviewRun"
    $report=Get-Content -LiteralPath "$dir\report.json" -Raw|ConvertFrom-Json
    $exe="$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena-Win64-Shipping.exe"
    if($report.result -ne 'passed' -or $report.kind -ne 'SoloRivals' -or $report.snapshot -ne $snapshot -or
       $report.sha256 -ne (Get-FileHash -LiteralPath $exe).Hash -or $report.matches.Count -ne 2 -or
       $report.firewallEventIds.Count -or $report.observations.Count -ne 2 -or
       @($report.observations|Where-Object {!$_.normalExit -or $_.samples -lt 5 -or $_.sockets.Count}).Count -or
       $report.matches[0].session -eq $report.matches[1].session){throw 'Unexpected package, session or exit report'}
    $keys=@()
    foreach($i in 0,1){
        $m=$report.matches[$i]
        $name=@('First','Second')[$i]
        if($report.observations[$i].client -ne $name){throw "Missing client observation for $name"}
        # Replay the expected menu trace independently of the match telemetry.
        $keys+=@("$name Down")*6+@("$name Enter")+@("$name Down")*4+@("$name Left")*(3+$i)
        $keys+="Escape","Enter","Escape","Down","Down","Enter","Up","Enter (quit)"|ForEach-Object {"$name $_"}
        $file=@(Get-ChildItem -LiteralPath "$dir\$name" -File -Recurse -Filter '*.jsonl')
        if($m.client -ne $name -or $file.Count -ne 1 -or $file[0].BaseName -cne $m.session -or
           $m.streamSha256 -ne (Get-FileHash -LiteralPath $file[0].FullName).Hash){throw "Changed evidence for $name"}
        $check=Confirm-SoloStream @(Get-Content -LiteralPath $file[0].FullName|ConvertFrom-Json) (1-$i) $m.beforeLeave
        foreach($k in $check.Keys){if(($check[$k] -join ',') -cne ($m.$k -join ',')){throw "Mismatch for $name $k"}}
    }
    if(($keys -join '|') -cne ($report.keys -join '|')){throw 'Unexpected opponent selection, leave or exit keys'}
}else{
    . "$PSScriptRoot\ShippingWindow.ps1"
    . "$PSScriptRoot\ShippingSolo.ps1"
    $proof=New-ShippingProof $PackageRoot SoloRivals -InstallPair:$InstallPair
    $dir=$proof.Dir
    try{
        $proof.Report.snapshot=$snapshot
        $proof.Report.matches=@()
        Invoke-SoloSelection $proof First 1
        Invoke-SoloSelection $proof Second 0
        if($proof.Report.matches[0].session -eq $proof.Report.matches[1].session){throw 'Duplicate telemetry session'}
        if((Get-FileHash -LiteralPath $proof.Exe).Hash -ne $proof.Report.sha256){throw 'Package changed during the tests'}
        $proof.Report.result='passed'
    }finally{Close-ShippingProof $proof}
}
"PASS Shipping solo duel, empty arena, return to setup and clean exits. Report $dir\report.json"
