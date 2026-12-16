# Fixed TestReviewedRoom -FixtureOnly contract. This is a regression for
# the four published test packages, never an installer for arbitrary files.
. "$PSScriptRoot\CommunityHost.ps1"

function Get-ShippingReviewedPlan([string]$Root){
    $plan=Get-ArenaReceiptPlan ProofTail $Root
    if(!$plan.Foundry -or $plan.Files.Count -ne 9 -or
       ($plan.Items.Id -join ',') -cne 'ProofBase,ProofWing,ProofLink,ProofTail' -or
       $plan.Review -cne '7833F2883DECA34D288C4787C582DB67CAA387FD93B388DCE8336DA2F92BEC74'){
        throw 'Expected the nine exact fixture files from TestReviewedRoom.ps1 -FixtureOnly'
    }
    $plan
}

function Get-ShippingReviewedLogins([string]$Text){
    # Known BLAKE3 PeerPin vectors, in effective rules order, not alphabetical
    # Mods browser order. The login pins differ from the install receipts.
    $parents=@(
        '8e2061b0b9da36f9c7011012356317cae618f12a8f7d3980389f5d479885f583'
        '6b47b4816744f34b2b2571ff9212a5b03c2151b220925e2a6d380e39135801ff'
        '688c557095a9a8e9cf015223e2e23e0831a3e0aa7e1978c2f683025ab2475da6'
    ) -join '-'
    $leaf='555509591a4b40b3297e885e5939c9abbdcb2c2a4d4314ff386de81bce650b56'
    $chain='foundry@1.0.0 -> community_proofbase@1.0.0 -> community_proofwing@1.0.0 -> community_prooflink@1.0.0 -> community_prooftail@1.0.0 rules=ea9ca64f3de69f7db5fbe89b80380801'
    $rooms=[regex]::Split($Text,'LogTemp: Display: MOD active ')
    if($rooms.Count -ne 4 -or $Text -match 'PreLogin failure:|HOST_PROFILE refused|MOD rejected' -or
       [regex]::Matches($Text,'LogNet: Login request:').Count -ne 6){
        throw 'Expected three consecutive reviewed rooms and six clean logins'
    }
    foreach($room in 1,2,3){
        $part=$rooms[$room]
        $requests=[regex]::Matches($part,'LogNet: Login request: ([^\r\n]+)')
        if(!$part.StartsWith($chain,[StringComparison]::Ordinal) -or
           [regex]::Matches($part,'HOST_PROFILE verified packages=4\b').Count -ne 1 -or
           [regex]::Matches($part,'ARENA COMMUNITY_PROOFTAIL opponents=0 speed=985\b').Count -ne 1 -or
           [regex]::Matches($part,'LogNet: Join succeeded:').Count -ne 2 -or $requests.Count -ne 2 -or
           $part -cnotmatch 'STATS session=([A-F0-9]{32})\b'){
            throw "Reviewed room $room missing the approved rule chain, speed or seats"
        }
        $session=$Matches[1]
        foreach($index in 0,1){
            $line=$requests[$index].Groups[1].Value
            $pins=[regex]::Matches($line,'\?(ArenaCommunity|ArenaBases)=([^?\s]*)','IgnoreCase')
            if($pins.Count -ne 2 -or $pins[0].Value -cne "?ArenaCommunity=$leaf" -or
               $pins[1].Value -cne "?ArenaBases=$parents" -or
               ($room -gt 1 -and $line -cnotmatch '\?Profile=Community_ProofTail(?=\?|\s|$)')){
                throw "Reviewed room $room login $($index+1) changed the leaf, parent order or travel profile"
            }
            # Do not copy unneeded user or machine identifiers into the report.
            [ordered]@{session=$session;request=$index+1;leaf=$pins[0].Groups[2].Value;bases=$pins[1].Groups[2].Value}
        }
    }
}

function Confirm-ShippingReviewed($Report,[string]$Directory){
    $meta=$Report['reviewed']
    if(!$meta -or $Report.mode -cne 'DM' -or $Report.arena -cne 'Foundry' -or
       $Report.server.goal -ne 1 -or $Report.observations.Count -ne 2 -or !$Report['baseReturn'] -or
       $meta.profile -cne 'Community_ProofTail' -or $meta.speed -ne 985 -or $meta.advanceMs -ne 530){
        throw 'Missing reviewed two-seat DM, target override or return to base'
    }
    foreach($seat in 'First','Second'){
        $plan=Get-ShippingReviewedPlan "$Directory\$seat\Saved\CommunityMods"
        if($meta.review -cne $plan.Review -or $meta.receipts -cne $plan.Receipt -or
           ($meta.packages -join ',') -cne ($plan.Items.Id -join ',')){throw "Changed $seat community receipts"}
    }
    $expected=@(
        'First M,First Left,First Left,First Down,First Enter,First J,First Enter'
        'Second M,Second Left,Second Left,Second Down,Second Enter,Second J,Second Enter'
        'First Enter,Second Enter,First W held,Second W held,First primary held'
        'First Enter,Second Enter,First W held,Second W held,Second primary held'
        'First Escape,First M,First Down,First Down,First Enter'
        'First Enter,First Escape,First Down,First Down,First Enter,First Up,First Enter (quit)'
        'Second Escape,Second Up,Second Enter (quit)'
    ) -join ','
    if(($Report['keys'] -join ',') -cne $expected){throw 'Unexpected profile selection, room, restoration or solo controls'}
    $logins=@(Get-ShippingReviewedLogins (Get-Content -LiteralPath "$Directory\Server.log" -Raw))
    if($meta.logins.Count -ne 6){throw 'Expected six saved profile logins'}
    for($i=0;$i -lt 6;$i++){
        $session=$Report.server.sessions[[int][Math]::Floor($i/2)]
        if($session.profile -cne 'COMMUNITY_PROOFTAIL' -or $session.session -cne $logins[$i].session){
            throw 'Login and authoritative session do not match'
        }
        foreach($field in 'request','leaf','bases','session'){
            if($meta.logins[$i][$field] -cne $logins[$i][$field]){throw "Saved login $i differs from the server"}
        }
    }
}
