#requires -Version 7.4
# Exercise the normal Shipping setup, match, pause, return and quit paths.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$PackageRoot)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\ShippingWindow.ps1"
function Get-ShippingStats($Client){
    $files=@(Get-ChildItem -LiteralPath $Client.Dir -Recurse -File -Filter '*.jsonl')
    if(!$files.Count){return}
    if($files.Count -ne 1){throw 'Unexpected additional match session'}
    $lines=Get-Content -LiteralPath $files[0].FullName -ErrorAction Stop
    foreach($line in $lines){
        if($line.EndsWith('}')){$line|ConvertFrom-Json}
    }
}
$proof=New-ShippingProof $PackageRoot Journey
try{
    $player=Start-ShippingClient $proof Player
    if(@(Get-ShippingStats $player).Count){throw 'Match began before setup input'}
    Send-ShippingKeys $proof $player Enter
    $deadline=(Get-Date).AddSeconds(32)
    do{
        Wait-ShippingStep $proof 440
        $rows=@(Get-ShippingStats $player)
        if($player.UI.Game.HasExited -or (Get-Date) -gt $deadline){
            throw "No first bot score following Enter. Observed $($rows.Count) telemetry events."
        }
    }until('score.frags' -in $rows.event)
    $first=$rows|Where-Object event -eq score.frags|Select-Object -First 1
    if($first.actor -lt 10001 -or $first.ms -le 0 -or 'score.deaths' -notin $rows.event -or
       $rows[0].event -ne 'round.open' -or $rows[0].map -ne 'PumpHouse' -or $rows[0].profile -ne 'FOUNDRY' -or
       @($rows|Where-Object event -eq participant.join).Count -ne 1 -or
       'round.close' -in $rows.event -or 'round.win' -in $rows.event){throw 'Unexpected solo session'}
    Write-Host "First bot score at $($first.ms) ms"
    $proof.Report.botScoreMs=$first.ms
    Send-ShippingKeys $proof $player Escape,Down,Down,Enter
    $deadline=(Get-Date).AddSeconds(12)
    do{
        Wait-ShippingStep $proof 420
        $rows=@(Get-ShippingStats $player)
        if($player.UI.Game.HasExited -or (Get-Date) -gt $deadline){throw 'No return to setup after Leave for lobby'}
    }until($rows[-1].event -eq 'round.close')
    $proof.Report.leaveMs=$rows[-1].ms
    # round.close belongs to the outgoing map. Give the fresh lobby time
    # to finish loading from a cold ZIP extraction before navigating it.
    Wait-ShippingStep $proof 4300
    Exit-ShippingSetup $proof $player
    $complete=@(Get-ShippingStats $player)
    if($complete.Count -ne $rows.Count -or $complete[-1].event -ne 'round.close'){throw 'Unexpected session after return'}
    $seq=0
    foreach($row in $complete){
        if($row.seq -ne (++$seq) -or $row.session -ne $complete[0].session){throw 'Incomplete stats stream'}
    }
    $proof.Report.events=$seq
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
"PASS Shipping solo, normal start, bot score, return to setup and quit. Report $($proof.Dir)\report.json"
