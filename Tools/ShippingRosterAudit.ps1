#requires -Version 7.4
# Read-only check for TestPairedReports. Confirm-ShippingHistory has rebuilt
# the timelines from Server.stats and checked the votes against Server.log.
function Confirm-ShippingRosterHistory($Audit){
    if($Audit['relayRoster'] -isnot [bool] -or !$Audit['relayRoster'] -or
       $Audit.mode -cne 'RELAY' -or $Audit.rounds.Count -ne 2 -or $Audit.server.sessions.Count -ne 3 -or
       !$Audit.Contains('flagRoutes') -or $Audit.flagRoutes.Count -ne 2){
        throw 'Expected two Relay roster matches and a fresh waiting room'
    }
    $other=if($Audit['replacement']){'Third'}else{'Second'}
    $names=@('First',$other)
    $keys=$Audit['keys']
    $join=@('First J','First Enter','Second J','Second Enter')
    if($other -eq 'Third'){
        $join+='Third J','Third Enter','Second Escape','Second Up','Second Enter (quit)','Third J','Third Enter'
    }
    $cursor=0
    foreach($inputKey in $join){
        if($keys[$cursor++] -cne $inputKey){throw "Unexpected Relay room admission controls at $inputKey"}
    }
    # First cycles forward, the other guest backward. The last two keys
    # explicitly restore Courier before either player starts the flag route.
    $digits=2,6,3,5,4,4,5,3,6,2,1,1
    foreach($index in 0,1,2){
        $stream=$Audit.server.sessions[$index]
        $rows=$stream.timeline
        $session=$stream.session
        $spawns=@($rows|Where-Object event -eq 'participant.spawn')
        $initial=@($rows|Where-Object {$_.event -eq 'relay.role' -and $_.ms -eq 0})
        if($spawns.Count -ne $initial.Count -or $spawns.Count -lt 2){
            throw "Missing Relay default role or unexpected announcement in $session"
        }
        foreach($spawn in $spawns){
            # seq starts at one. Each spawn must immediately announce its
            # own default role, including both joins in the final lobby.
            $default=$rows[$spawn.seq]
            if($spawn.ms -ne 0 -or $default.event -cne 'relay.role' -or $default.actor -ne $spawn.actor -or
               $default.ms -ne 0 -or $default.value -ne 0){throw "Wrong spawn role in $session at $($spawn.seq)"}
        }
        $changes=@($rows|Where-Object {$_.event -eq 'relay.role' -and $_.ms -gt 0})
        if($rows|Where-Object {$_.event -like 'relay.*' -and $_.event -cne 'relay.role'}){
            throw "Unexpected support action during the unboosted route in $session"
        }
        if($index -eq 2){
            if($session -cne $Audit.finalRoom -or $changes.Count -or $spawns.Count -ne 2){
                throw 'Final Relay lobby must start clean with two Couriers'
            }
            break
        }
        $round=$Audit.rounds[$index]
        $take=@($rows|Where-Object event -eq 'objective.take')
        if($round.session -cne $session -or $changes.Count -ne $digits.Count -or $take.Count -ne 1 -or
           $changes[-1].seq -ge $take[0].seq -or $changes[0].seq -le $initial[-1].seq){
            throw "Expected exactly twelve role changes between spawn and flag take in $session"
        }
        foreach($name in $names){
            if($keys[$cursor++] -cne "$name Enter"){throw "Missing $name ready control in $session"}
        }
        for($k=0;$k -lt $digits.Count;++$k){
            $seat=$k%2
            $stroke=$keys[$cursor++]
            if($stroke -cne "$($names[$seat]) role $($digits[$k])"){throw "Wrong Relay role input at $($k+1) in $session"}
            # Vote order identifies each process. Join order can reverse on
            # travel. Server seq resolves actions within the same millisecond.
            $event=$changes[$k]
            if($event.actor -ne $round.voters[$seat] -or $event.value -ne $digits[$k]-1){
                throw "Role event $($event.seq) disagrees with $stroke in $session"
            }
        }
        $route=$Audit.flagRoutes[$index]
        if($route.client -cne $names[$index] -or $route.arena -cne $Audit.arena -or
           $route.team -ne $round.winnerTeam -or !$route.legs.Count){
            throw "Missing winning flag route after Courier return in $session"
        }
        foreach($leg in $route.legs){
            $prefix="$($route.client) $($leg.key) held "
            if($leg.key -cnotin 'W','A','S','D' -or !$keys[$cursor++].StartsWith($prefix,[StringComparison]::Ordinal)){
                throw "Unexpected movement or extra role input in $session"
            }
        }
    }
    $exit=if($Audit['baseReturn']){
        'First Escape','First Enter','First Escape','First Down','First Down','First Enter','First Up','First Enter (quit)'
    }else{'First Escape','First Up','First Enter (quit)'}
    $exit+="$other Escape","$other Up","$other Enter (quit)"
    if($keys.Count -ne $cursor+$exit.Count -or ($keys[$cursor..($keys.Count-1)] -join ',') -cne ($exit -join ',')){
        throw 'Unexpected input after return to the fresh Relay lobby'
    }
    Write-Host "Verified 24 ordered role controls, server changes and Courier resets in $($Audit.arena)."
}
