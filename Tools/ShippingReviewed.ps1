# Only accept exact exports from TestReviewedRoom -FixtureOnly or TestCatalogPack -Export.
. "$PSScriptRoot\CommunityHost.ps1"

# Regenerate these fixed values together when the built-in arena digest changes.
# Receipt and Review come from Get-ArenaReceiptPlan on the approved export.
# Leaf and Equipment come from the matching community admission login.
function Get-ShippingCatalogVector {
    param([switch]$ArtPack,[switch]$ResourcePack,[switch]$IntervalPack)
    if($IntervalPack){
        return @{
            Receipt='41271932becb1b2a627e0a4617f560616c1fe2832bd400a03d815b73df50fb99'
            Review='4B121F97D89775347A92E683067F6C36865B58475F203F2195ACA7ED9C4F781C'
            Leaf='be5e6cab2145925b0a10ad77db2a578694584ad87222f33610f8b47fc6a8cdd4'
            Equipment='ad428a89f02e61386736879b00ded24b08d425f7317494d3c27f8351d28d9d0d'
        }
    }
    if($ResourcePack){
        return @{
            Receipt='543a385313786a675f59767548810fef0bc864809e72cf78a0a8477352a9bfbc'
            Review='35322FE03AD1FBF4901E8567DD629A6EDC02D8D4CE8C0A87DDE74F1A473DBF7C'
            Leaf='56bfc92d74d59172644af95a35f43706e101186fa2576ca2a96e4bccbd57bcef'
            Equipment='ad428a89f02e61386736879b00ded24b08d425f7317494d3c27f8351d28d9d0d'
        }
    }
    if($ArtPack){
        return @{
            Receipt='920d869d2937ba524c8b344f313dae6497a32561af1a43c1dbbe6ed0d02f700e'
            Review='24499CDFF84D578F2B4A396A623D76F74784B7330B82BC1C406D18D59401BF89'
            Leaf='f78fc757fe67770d006402629023e5b5d32f6ac9adfbdd6e7f267840d257d385'
            Equipment='ad428a89f02e61386736879b00ded24b08d425f7317494d3c27f8351d28d9d0d'
        }
    }
    @{
        Receipt='a5efff74d07690d0bff0d26d2a63d47f93aa7aacbcd653c04505ea696548d057'
        Review='663EF5248910589D5F511FDBFAAB43D1C0114FC1017A3392550830DBB8E1B456'
        Leaf='9b3e0c4c2e82af4b6a2819a08e97d71543582690483825e9a959ff2363b7bada'
        Equipment='ad428a89f02e61386736879b00ded24b08d425f7317494d3c27f8351d28d9d0d'
    }
}

function Get-ShippingReviewedPlan([string]$Root,[switch]$CatalogPack,[switch]$ArtPack,[switch]$ResourcePack,[switch]$IntervalPack){
    if($CatalogPack){
        $vector=Get-ShippingCatalogVector -ArtPack:$ArtPack -ResourcePack:$ResourcePack -IntervalPack:$IntervalPack
        $id=if($IntervalPack){'CadenceDuel'}elseif($ResourcePack){'TempoDuel'}elseif($ArtPack){'GlyphDuel'}else{'CrestDuel'}
        $plan=Get-ArenaReceiptPlan $id $Root
        $names=@(Get-ChildItem -LiteralPath $Root -Force | ForEach-Object Name | Sort-Object)
        if(!$plan.Foundry -or $plan.Files.Count -ne 2 -or $plan.Items.Count -ne 1 -or
           ($names -join ',') -cne "$id.profile.json,$id.profile.json.pin" -or
           $plan.Id -cne $id -or $plan.Items[0].Version -cne '1.0.0' -or
           $plan.Catalog -cne 'arena@1' -or $plan.CatalogMask -ne 7 -or $plan.CatalogNames -cne 'PULSE, TIDE, NOVA' -or
           $plan.Receipt -cne $vector.Receipt -or $plan.Review -cne $vector.Review){
            throw "Expected the two exact $id files from TestCatalogPack.ps1 -Export"
        }
        return $plan
    }
    $plan=Get-ArenaReceiptPlan ProofTail $Root
    if(!$plan.Foundry -or $plan.Files.Count -ne 9 -or
       ($plan.Items.Id -join ',') -cne 'ProofBase,ProofWing,ProofLink,ProofTail' -or
       $plan.Review -cne '7833F2883DECA34D288C4787C582DB67CAA387FD93B388DCE8336DA2F92BEC74'){
        throw 'Expected the nine exact fixture files from TestReviewedRoom.ps1 -FixtureOnly'
    }
    $plan
}

function Get-ShippingReviewedLogins([string]$Text,[switch]$CatalogPack,[switch]$ArtPack,[switch]$ResourcePack,[switch]$IntervalPack){
    # Known BLAKE3 PeerPin vectors, in effective rules order, not alphabetical
    # Mods browser order. The login pins differ from the install receipts.
    $parents=@(
        '8e2061b0b9da36f9c7011012356317cae618f12a8f7d3980389f5d479885f583'
        '6b47b4816744f34b2b2571ff9212a5b03c2151b220925e2a6d380e39135801ff'
        '688c557095a9a8e9cf015223e2e23e0831a3e0aa7e1978c2f683025ab2475da6'
    ) -join '-'
    $leaf='555509591a4b40b3297e885e5939c9abbdcb2c2a4d4314ff386de81bce650b56'
    $chain='foundry@1.0.0 -> community_proofbase@1.0.0 -> community_proofwing@1.0.0 -> community_prooflink@1.0.0 -> community_prooftail@1.0.0 rules=ea9ca64f3de69f7db5fbe89b80380801'
    $profile='Community_ProofTail'
    $packages=4
    $speed=985
    $pinCount=2
    if($CatalogPack){
        $parents=''
        $vector=Get-ShippingCatalogVector -ArtPack:$ArtPack -ResourcePack:$ResourcePack -IntervalPack:$IntervalPack
        $leaf=$vector.Leaf
        $chain='foundry@1.0.0 -> community_crestduel@1.0.0 rules=142e5282ca1ad4d4832e32904991ac5d'
        $profile='Community_CrestDuel'
        if($IntervalPack){
            $profile='Community_CadenceDuel'
            $chain='foundry@1.0.0 -> community_cadenceduel@1.0.0 rules=b01e31a7a34038f9cf19545ff425fc10'
        }elseif($ResourcePack){
            $profile='Community_TempoDuel'
            $chain='foundry@1.0.0 -> community_tempoduel@1.0.0 rules=e67b64dbe8d7d08a42074cc3a509cfef'
        }elseif($ArtPack){
            $profile='Community_GlyphDuel'
            $chain='foundry@1.0.0 -> community_glyphduel@1.0.0 rules=310685c98136393122dd502a5ad221a8'
        }
        $packages=1
        $speed=950
        $pinCount=1
    }
    $rooms=[regex]::Split($Text,'LogTemp: Display: MOD active ')
    if($rooms.Count -ne 4 -or $Text -match 'PreLogin failure:|HOST_PROFILE refused|MOD rejected' -or
       [regex]::Matches($Text,'LogNet: Login request:').Count -ne 6){
        throw 'Expected three consecutive reviewed rooms and six clean logins'
    }
    foreach($room in 1,2,3){
        $part=$rooms[$room]
        $requests=[regex]::Matches($part,'LogNet: Login request: ([^\r\n]+)')
        if(!$part.StartsWith($chain,[StringComparison]::Ordinal) -or
           [regex]::Matches($part,"HOST_PROFILE verified packages=$packages\b").Count -ne 1 -or
           [regex]::Matches($part,"ARENA $($profile.ToUpperInvariant()) opponents=0 speed=$speed(?=\s|$)").Count -ne 1 -or
           [regex]::Matches($part,'LogNet: Join succeeded:').Count -ne 2 -or $requests.Count -ne 2 -or
           $part -cnotmatch 'STATS session=([A-F0-9]{32})\b'){
            throw "Reviewed room $room missing the approved rule chain, speed or seats"
        }
        $session=$Matches[1]
        foreach($index in 0,1){
            $line=$requests[$index].Groups[1].Value
            if($CatalogPack){
                $equipment=[regex]::Matches($line,'\?ArenaEquipment=([^?\s]*)','IgnoreCase')
                if($equipment.Count -ne 1 -or $equipment[0].Value -cne "?ArenaEquipment=$($vector.Equipment)"){
                    throw "$profile room $room login $($index+1) has the wrong stock catalog"
                }
            }
            $pins=[regex]::Matches($line,'\?(ArenaCommunity|ArenaBases)=([^?\s]*)','IgnoreCase')
            if($pins.Count -ne $pinCount -or $pins[0].Value -cne "?ArenaCommunity=$leaf" -or
               (!$CatalogPack -and $pins[1].Value -cne "?ArenaBases=$parents") -or
               ($room -gt 1 -and $line -cnotmatch "\?Profile=$profile(?=\?|\s|$)")){
                throw "Reviewed room $room login $($index+1) changed the leaf, parent order or travel profile"
            }
            # Do not copy unneeded user or machine identifiers into the report.
            [ordered]@{session=$session;request=$index+1;leaf=$pins[0].Groups[2].Value;bases=$parents}
        }
    }
}

function Confirm-ShippingReviewed($Report,[string]$Directory){
    $meta=$Report['reviewed']
    $intervalPack=$meta -and $meta.profile -ceq 'Community_CadenceDuel'
    $resourcePack=$intervalPack -or ($meta -and $meta.profile -ceq 'Community_TempoDuel')
    $artPack=$resourcePack -or ($meta -and $meta.profile -ceq 'Community_GlyphDuel')
    $catalogPack=$artPack -or ($meta -and $meta.profile -ceq 'Community_CrestDuel')
    $profile=if($catalogPack){$meta.profile}else{'Community_ProofTail'}
    $speed=if($catalogPack){950}else{985}
    $advance=if($catalogPack){550}else{530}
    if(!$meta -or $Report.mode -cne 'DM' -or $Report.arena -cne 'Foundry' -or
       $Report.server.goal -ne 1 -or $Report.observations.Count -ne 2 -or !$Report['baseReturn'] -or
       $meta.profile -cne $profile -or $meta.speed -ne $speed -or $meta.advanceMs -ne $advance){
        throw 'Missing reviewed two-seat DM, target override or return to base'
    }
    foreach($seat in 'First','Second'){
        $plan=Get-ShippingReviewedPlan "$Directory\$seat\Saved\CommunityMods" -CatalogPack:$catalogPack -ArtPack:$artPack -ResourcePack:$resourcePack -IntervalPack:$intervalPack
        if($catalogPack -and ($meta.catalog -cne $plan.Catalog -or $meta.catalogMask -ne $plan.CatalogMask -or
           $meta.catalogNames -cne $plan.CatalogNames)){throw "Changed $seat catalog selection"}
        if($meta.review -cne $plan.Review -or $meta.receipts -cne $plan.Receipt -or
           ($meta.packages -join ',') -cne ($plan.Items.Id -join ',')){throw "Changed $seat community receipts"}
    }
    $expected=@(
        foreach($seat in 'First','Second'){
            "$seat M"
            "$seat Left"
            if(!$catalogPack){"$seat Left"}
            "$seat Down,$seat Enter,$seat J,$seat Enter"
        }
        'First Enter,Second Enter,First W held,Second W held,First primary held'
        'First Enter,Second Enter,First W held,Second W held,Second primary held'
        'First Escape,First M,First Down,First Down,First Enter'
        'First Enter,First Escape,First Down,First Down,First Enter,First Up,First Enter (quit)'
        'Second Escape,Second Up,Second Enter (quit)'
    ) -join ','
    if(($Report['keys'] -join ',') -cne $expected){throw 'Unexpected profile selection, room, restoration or solo controls'}
    $logins=@(Get-ShippingReviewedLogins (Get-Content -LiteralPath "$Directory\Server.log" -Raw) -CatalogPack:$catalogPack -ArtPack:$artPack -ResourcePack:$resourcePack -IntervalPack:$intervalPack)
    if($meta.logins.Count -ne 6){throw 'Expected six saved profile logins'}
    for($i=0;$i -lt 6;$i++){
        $session=$Report.server.sessions[[int][Math]::Floor($i/2)]
        if($session.profile -cne $profile.ToUpperInvariant() -or $session.session -cne $logins[$i].session){
            throw 'Login and authoritative session do not match'
        }
        foreach($field in 'request','leaf','bases','session'){
            if($meta.logins[$i][$field] -cne $logins[$i][$field]){throw "Saved login $i differs from the server"}
        }
    }
}
