# A fresh setup and the return from a dedicated server use the same path.
function Get-ShippingStats($Client){
    $files=@(Get-ChildItem -LiteralPath $Client.Dir -Recurse -File -Filter '*.jsonl')
    if(!$files.Count){return}
    if($files.Count -ne 1){throw 'Unexpected additional match session'}
    $lines=Get-Content -LiteralPath $files[0].FullName -ErrorAction Stop
    foreach($line in $lines){
        if($line.EndsWith('}')){$line|ConvertFrom-Json}
    }
}
function Confirm-ShippingSoloRoster([string]$PackageRoot,$Rows,$First){
    $src=Join-Path $PackageRoot 'Project\Source\ModArena\ArenaTeamBots.cpp'
    $rivals=(Test-Path -LiteralPath $src) -and (Select-String -LiteralPath $src -Quiet -SimpleMatch 'bool SoloDeathmatch(')
    $joins=@($Rows|Where-Object event -eq participant.join)
    $human=@($joins|Where-Object actor -lt 10001)
    $bots=@($joins|Where-Object actor -ge 10001)
    if(!$First -or $human.Count -ne 1 -or $human[0].seq -ge $First.seq -or
       (!$rivals -and $bots.Count)){
        throw 'Solo participant count does not match the packaged rules'
    }
    if($rivals -and ((@($bots.actor|Sort-Object) -join ',') -ne '10001,10002,10003,10004' -or
       $First.actor -notin $bots.actor -or @($joins|Where-Object {$_.value -ne -1 -or $_.seq -ge $First.seq}).Count)){
        throw 'Expected four independent rivals before the first point'
    }
    return $human[0]
}

function Invoke-ShippingSolo($proof,$player,$Receipt){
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
       'round.close' -in $rows.event -or 'round.win' -in $rows.event){throw 'Unexpected solo session'}
    $null=Confirm-ShippingSoloRoster $proof.PackageRoot $rows $first
    Write-Host "First bot score at $($first.ms) ms"
    $Receipt.botScoreMs=$first.ms
    Send-ShippingKeys $proof $player Escape,Down,Down,Enter
    $deadline=(Get-Date).AddSeconds(12)
    do{
        Wait-ShippingStep $proof 420
        $rows=@(Get-ShippingStats $player)
        if($player.UI.Game.HasExited -or (Get-Date) -gt $deadline){throw 'No return to setup after Leave for lobby'}
    }until($rows[-1].event -eq 'round.close')
    $Receipt.leaveMs=$rows[-1].ms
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
    if($complete.event -like 'salt.*' -or $complete.event -like 'relay.*' -or 'score.team' -in $complete.event){
        throw 'Conversion or team events leaked into base Deathmatch'
    }
    $file=Get-ChildItem -LiteralPath $player.Dir -Recurse -File -Filter '*.jsonl'
    $Receipt.session=$complete[0].session
    $Receipt.streamSha256=(Get-FileHash -LiteralPath $file.FullName).Hash
    $Receipt.events=$seq
}
