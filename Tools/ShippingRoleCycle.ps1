#requires -Version 7.4
# Start at the home spawns just after live play begins. Both sides finish
# as Courier so the normal capture route still tests unboosted travel.
function Invoke-ShippingRoleCycle($Proof,$Players){
    foreach($step in 1..6){
        foreach($side in 0,1){
            $client=$Players[$side]
            $choice=if($side -eq 0){1+$step%6}else{7-$step}
            $code=48+$choice
            $client.UI.Key($code,$true)
            try{Start-Sleep -Milliseconds 150}finally{$client.UI.Key($code,$false)}
            $Proof.Report.keys+="$($client.Name) role $choice"
        }
        Wait-ShippingStep $Proof 320
    }
}

function Confirm-ShippingRoleCycle($Report){
    if($Report.rounds.Count -ne 2 -or $Report.server.sessions.Count -ne 3){throw 'Expected two games and a fresh lobby'}
    $expected='1,2,3,4,5,0','5,4,3,2,1,0'
    foreach($round in $Report.rounds){
        $stream=@($Report.server.sessions|Where-Object session -eq $round.session)
        if($stream.Count -ne 1){throw 'No unique authoritative session for role changes'}
        $take=@($stream[0].timeline|Where-Object event -eq 'objective.take')
        if($take.Count -ne 1){throw 'No unique flag take after role cycle'}
        foreach($seat in 0,1){
            $voter=$round.voters[$seat]
            $roles=@($stream[0].timeline|Where-Object {
                $_.event -eq 'relay.role' -and $_.actor -eq $voter -and $_.ms -gt 0
            })
            if(($roles.value -join ',') -ne $expected[$seat] -or $roles[-1].seq -ge $take[0].seq){
                throw "Wrong live role order for participant $voter in $($round.session) [$($roles.value -join ',')]"
            }
        }
    }
    if($Report.server.sessions[2].timeline|Where-Object {$_.event -eq 'relay.role' -and $_.value -ne 0}){
        throw 'Final lobby retained a non-default role'
    }
    Write-Host 'Verified 24 role changes across both players, capture and rematch.'
}
