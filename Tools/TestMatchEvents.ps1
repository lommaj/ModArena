param([Parameter(Mandatory)][string]$Path,[switch]$Stress,[switch]$Handoff,[string]$Mode="DM")
$ErrorActionPreference='Stop'
$rows=@(Get-Content -LiteralPath $Path | ConvertFrom-Json)
if(!$rows.Count -or $rows[0].event -ne 'round.open' -or $rows[-1].event -ne 'round.close'){throw 'Missing round boundary'}
$session=$rows[0].session
$stamp=0
$seq=0
foreach($row in $rows){
    $seq++
    if($row.version -ne 1 -or $row.session -cne $session -or $row.seq -ne $seq -or $row.ms -lt $stamp -or !$row.map -or !$row.profile){throw "Invalid envelope at $seq"}
    $stamp=$row.ms
}
function Assert-EventCount([string]$Name,[int]$Count){
    $actual=@($rows|Where-Object event -eq $Name).Count
    if($actual -ne $Count){throw "Expected $Count occurrences of $Name, got $actual"}
}
if($Handoff){
    Assert-EventCount participant.join 4
    Assert-EventCount participant.leave 4
    Assert-EventCount round.win 1
    if($Mode -eq 'SALTRUN'){
        Assert-EventCount score.team 3
        Assert-EventCount score.deaths 2
        Write-Output "$seq ordered Salt Run events verified through spectating and side swap"
        return
    }
    if($Mode -eq 'CTF'){
        Assert-EventCount score.team 1
        Assert-EventCount objective.return 1
        Assert-EventCount objective.capture 1
        Assert-EventCount round.overtime 1
    }else{
        Assert-EventCount score.team 3
        Assert-EventCount objective.freeze 7
        Assert-EventCount score.frags 0
        Assert-EventCount score.deaths 0
    }
    Write-Output "$seq ordered $Mode events verified through disconnect and late join"
    return
}
$joins=if($Stress -or $Mode -in @('FREEZE','INSTAFREEZE')){3}else{2}
Assert-EventCount participant.join $joins
Assert-EventCount participant.leave $joins
if($Mode -in @('FREEZE','INSTAFREEZE')){
    # One freeze and rescue, three frozen in the tied wipe, then
    # two opponents frozen for each of the three scoring wipes.
    Assert-EventCount objective.freeze 10
    Assert-EventCount objective.thaw 1
    Assert-EventCount score.frags 0
    Assert-EventCount score.deaths 0
    Assert-EventCount score.team 3
    $points=@($rows|Where-Object event -eq 'score.team')
    $blue=@($rows|Where-Object { $_.event -eq 'participant.join' -and $_.value -eq 1 })
    if($blue.Count -ne 1 -or ($points.value -join ',') -ne '1,2,3' -or
       ($points|Where-Object actor -ne $blue[0].actor) -or
       @($rows|Where-Object { $_.seq -lt $points[0].seq -and $_.event -eq 'objective.freeze' }).Count -ne 6){
        throw 'Tied wipe, point sequence or scoring team mismatch'
    }
    Assert-EventCount round.win 1
    Write-Output "$seq ordered $Mode events verified in $Path"
    return
}
if($Mode -eq 'INSTAGIB'){
    Assert-EventCount impact.damage 2
    Assert-EventCount score.frags 3
    Assert-EventCount score.deaths 2
    Assert-EventCount round.win 1
    Write-Output "$seq ordered $Mode events verified in $Path"
    return
}
if($Mode -ne 'DM'){
    $total=if($Mode -in @('TDM','SALTRUN')){2}else{3}
    Assert-EventCount score.team $total
    Assert-EventCount round.win 1
    if($Mode -eq 'CTF'){
        Assert-EventCount objective.capture 3
        Assert-EventCount objective.drop 1
        Assert-EventCount objective.take 5
        Assert-EventCount objective.return 2
    }
    Write-Output "$seq ordered $Mode events verified in $Path"
    return
}
Assert-EventCount impact.damage 4
Assert-EventCount pickup.health 1
Assert-EventCount score.deaths 2
Assert-EventCount mod.active 1
if($Stress){
    Assert-EventCount score.frags 2
    Assert-EventCount round.win 0
}else{
    Assert-EventCount score.frags 3
    Assert-EventCount round.win 1
    $win=$rows|Where-Object event -eq round.win
    $scores=@($rows|Where-Object event -eq score.frags)
    if($win.value -ne 2 -or $win.actor -ne $scores[-1].actor -or $scores[-1].value -ne 2){throw 'Stats report disagrees with host'}
}
Write-Output "$seq ordered v1 events verified in $Path"
