# Check the two Salt Run scripted scenarios in TestLocalSession. This only
# reads in-memory events, so a recorded session can also be checked offline.
param([Parameter(Mandatory)][object[]]$Rows,[switch]$Handoff)
$ErrorActionPreference='Stop'
$joins=@($Rows | Where-Object event -eq participant.join)
if($Handoff){
    if($joins.Count -ne 4 -or $joins[-1].actor -in $joins[0..2].actor){throw 'Expected a new replacement participant'}
    $actor=$joins[-1].actor
    # Joining Live creates a spectator pawn. Buy and Live each spawn the
    # new participant in both subsequent rounds. End balances are capped at 10.
    $trace=@($Rows | Where-Object {$_.actor -eq $actor -and $_.event -in 'participant.spawn','salt.credits'} |
        ForEach-Object {if($_.event -eq 'salt.credits'){"cr$($_.value)"}else{"spawn$($_.value)"}})
    if(($trace -join ',') -cne 'spawn1,cr4,spawn2,spawn3,cr8,cr8,spawn4,spawn5,cr10'){
        throw "Replacement received an incorrect payout or spawn sequence. Observed $($trace -join ',')"
    }
    Write-Output 'Replacement opened at 4 credits, then earned 8 and 10 after playing.'
}else{
    if($joins.Count -ne 2){throw 'Expected two Salt Run participants'}
    $actor=$joins[1].actor
    $death=@($Rows | Where-Object {$_.actor -eq $actor -and $_.event -eq 'score.deaths'})
    if($death.Count -ne 1){throw 'Expected one elimination of the second participant'}
    $balances=@($Rows | Where-Object {$_.actor -eq $actor -and $_.event -eq 'salt.credits'})
    $before=@($balances | Where-Object seq -lt $death[0].seq)
    $after=@($balances | Where-Object seq -gt $death[0].seq)
    if(!$before.Count -or $before[-1].value -ne 0 -or $after.Count -ne 1 -or $after[0].value -ne 2){
        throw 'Eliminated participant did not receive exactly one loss payout from 0 to 2'
    }
    Write-Output 'Eliminated participant received the loss reward exactly once.'
}
