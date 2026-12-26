# Called after the regular follow or freeze verifier has checked gameplay,
# public hand components, camera permissions, private inventory and cleanup.
function Confirm-GearAppearances {
    param(
        [Parameter(Mandatory)][string]$Folder,
        [Parameter(Mandatory)][ValidateSet('DM','FREEZE','INSTAFREEZE')][string]$Mode,
        [Parameter(Mandatory)][ValidateCount(3,3)][ValidateSet('Amber','Jade','Orchid','Ash')][string[]]$Outfits,
        [switch]$LegacyPulse
    )
    $dm=$Mode -eq 'DM'
    $pulse=if($LegacyPulse){'SM_Pulse'}else{'SM_Pulse158'}
    $players=if($dm){'Aster','Birch','Cedar'}else{'Frost','Ocean','Ember'}
    $catalog='amber','jade','orchid','ash'
    $looks=@(foreach($entry in $Outfits){[array]::IndexOf($catalog,$entry.ToLowerInvariant())})
    $hostText=Get-Content -LiteralPath "$Folder\Server\Game.log" -Raw
    if($hostText -match 'unknown outfit|ROOK dressed|ROOK skipped|COLLECTOR equipped|COLLECTOR procedural fallback'){
        throw "Unexpected host fallback or presentation in $Folder"
    }
    $sessions=[regex]::Matches($hostText,'STATS session=([A-F0-9]{32})')
    if($sessions.Count -ne (1+[int](!$dm))){throw "Wrong match count in $Folder"}
    $clientText=@(foreach($alias in $players){Get-Content -LiteralPath "$Folder\$alias\Game.log" -Raw})
    $report=@()
    for($match=0;$match -lt $sessions.Count;$match++){
        $number=$match+1
        $session=$sessions[$match].Groups[1].Value
        $start=$sessions[$match].Index
        $end=if($number -lt $sessions.Count){$sessions[$number].Index}else{$hostText.Length}
        $serverRoom=$hostText.Substring($start,$end-$start)
        $milestone=if($dm){'GEARFOLLOW check role=0 phase=ready'}else{"ICEGEAR waiting room=$number role=0 mode=$Mode"}
        $ordered=[regex]::Match($serverRoom,"$milestone ids=(\d+,\d+,\d+)")
        if(!$ordered.Success){throw "Missing roster in $Folder match $number"}
        $actors=[int[]]$ordered.Groups[1].Value.Split(',')
        $joins=@(Get-Content -LiteralPath "$Folder\Server\Saved\Stats\$session.jsonl" |
            ConvertFrom-Json | Where-Object event -eq participant.join)
        if($joins.Count -ne 3 -or ($actors | Sort-Object -Unique).Count -ne 3){throw 'Ambiguous appearance roster'}
        $teams=@(foreach($actor in $actors){
            $entry=@($joins|Where-Object actor -eq $actor)
            if($entry.Count -ne 1){throw "Missing contestant $actor in $session"}
            [int]$entry[0].value
        })
        $expectedTeams=if($dm){'-1,-1,-1'}else{'0,0,1'}
        if((($teams|Sort-Object) -join ',') -ne $expectedTeams){throw "Unexpected teams in $session"}
        # Order can change on rematch. Bind each requested appearance to the
        # alias used by the fixture and use the server's IDs to recover teams.
        for($index=0;$index -lt 3;$index++){
            $id=$looks[$index]
            $alias=$players[$index]
            $avatar='rook1_'+$catalog[$id]
            $identity=[regex]::Escape("?ArenaAlias=$($alias)?ArenaTeam=-1?ArenaStyle=$($id)?ArenaAvatar=$avatar")
            foreach($step in 'Login','Join'){
                $link=[regex]::Matches($serverRoom,"LogNet: $step request: [^\r\n]*$identity(?=\?|\s)")
                if($link.Count -ne 1 -or $link[0].Index -ge $ordered.Index){
                    throw "Unexpected $step identity for $alias in $session"
                }
            }
            $text=$clientText[$index]
            if($text -match 'unknown outfit|ROOK skipped|COLLECTOR procedural fallback'){throw "Appearance fallback for $alias"}
            $role=$index+1
            $begin=if($match){$text.IndexOf("ICEGEAR results room=1 role=$role ")}else{0}
            $boundary=if($dm){"GEARFOLLOW check role=$role phase=ready "}else{"ICEGEAR live room=$number role=$role "}
            $limit=$text.IndexOf($boundary)
            if($begin -lt 0 -or $limit -le $begin){throw "Missing $boundary for $alias"}
            $matchText=$text.Substring($begin,$limit-$begin)
            $expected=foreach($other in 0..2){
                if($other -ne $index){"$($looks[$other])/$($teams[$other])"}
            }
            $seen=foreach($row in [regex]::Matches($matchText,'ROOK dressed SK_Rook style=([0-3]) team=(-1|0|1) bones=89 slots=10\b')){
                "$($row.Groups[1].Value)/$($row.Groups[2].Value)"
            }
            if((($expected|Sort-Object) -join ',') -cne (($seen|Sort-Object) -join ',') -or
               [regex]::Matches($text,'ROOK dressed SK_Rook style=').Count -ne 2*$sessions.Count){
                throw "Observer $alias did not receive the expected two remote rigs in $session"
            }
            $fallen=[regex]::Matches($text,'ROOK dressed SK_RookSleeves style=([0-3]) team=-1 bones=89 slots=10\b')
            if($dm){
                $follow=$text.IndexOf("GEARFOLLOW check role=$role phase=follow ")
                $swap=$text.IndexOf("GEARFOLLOW check role=$role phase=switch ")
                $handoff=$text.IndexOf("GEARFOLLOW check role=$role phase=handoff ")
                if($fallen.Count -ne 2 -or $fallen[0].Groups[1].Value -ne $looks[0] -or
                    $fallen[1].Groups[1].Value -ne $looks[1] -or
                    $fallen[0].Index -le $limit -or $fallen[0].Index -ge $follow -or
                    $fallen[1].Index -le $swap -or $fallen[1].Index -ge $handoff){
                    throw "Outfit lost on elimination for observer $alias in $session"
                }
                # Each presenter logs a shell once on first use. Aster's
                # followed presenter builds Tide then Pulse. Birch follows Nova.
                if($index -eq 0 -and
                   (!$text.Substring($limit,$follow-$limit).Contains('COLLECTOR equipped SM_Tide ') -or
                    !$text.Substring($follow,$swap-$follow).Contains("COLLECTOR equipped $pulse "))){
                    throw 'Missing live change on the followed kit'
                }
                if($index -eq 1 -and !$text.Substring($swap,$handoff-$swap).Contains('COLLECTOR equipped SM_Nova ')){
                    throw 'Missing second followed kit'
                }
            }elseif($text.Contains('ROOK dressed SK_RookSleeves')){throw 'Frozen player incorrectly received fallen rig'}
        }
        $report+=[ordered]@{session=$session;players=$players;actors=$actors;teams=$teams;outfits=$Outfits;remoteRigs=6}
    }
    Write-Host "Verified $Mode remote rigs and team assignments for $($Outfits -join ', ')"
    return [ordered]@{mode=$Mode;matches=$report}
}
