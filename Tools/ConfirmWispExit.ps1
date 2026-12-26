#requires -Version 7.4
# Check the two 1280x720 Circuit owner takes against the final camera and socket.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Log)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$take=Get-Content -LiteralPath $Log -Raw
if($take -notmatch 'REEL finish frames=300 .* reason=complete' -or
   $take -notmatch 'REEL focusEnd key=8 accepted=3 stray=0' -or
   $take -notmatch 'REEL surface f=299 map=(Spillway|PumpHouse) mesh=SM_Wisp158 .*fov=106.00 fp=74.00'){
    throw "Incomplete or incompatible Wisp owner take in $Log"
}
$arena=$Matches[1]
$shots=[regex]::Matches($take,'REEL alternate f=(\d+) life=(\d+) rmb=([01]) ammo=(\d+) remaining=(\d+)')
$draws=[regex]::Matches($take,'REEL exit f=(\d+) id=(\d+) gapCm=([\d.]+) gapPx=([\d.]+) widthPx=([\d.]+) engine=(\d+)')
$meshes=[regex]::Matches($take,'WISP mesh view=owner alt=([01]) id=(\d+) engine=(\d+) visible=1 scale=[\d.]+ depth=[\d.]+ gap=[\d.]+')
if($shots.Count -ne 3 -or $draws.Count -ne 11 -or $meshes.Count -ne 11){throw 'Expected three releases and eleven visible owner launches'}
$seen=@{}
$worst=0.
$smallest=1e6
for($i=0;$i -lt $draws.Count;++$i){
    $d=$draws[$i].Groups
    $id=$d[2].Value
    $seen.Add($id,$true)
    $index=if($i -lt 6){0}elseif($i -lt 8){1}else{2}
    $shot=$shots[$index].Groups
    $alt=[int]($i -ge 8)
    $same=@($meshes|Where-Object {$_.Groups[2].Value -eq $id -and $_.Groups[3].Value -eq $d[6].Value -and [int]$_.Groups[1].Value -eq $alt})
    $puff=[regex]::Matches($take,"WISP trail id=$id ahead=([-\d.]+)")
    if($same.Count -ne 1 -or $puff.Count -ne 1 -or [double]$puff[0].Groups[1].Value -le 0 -or
       [int]$d[1].Value -ne ([int]$shot[1].Value+1) -or [int]$shot[3].Value -ne $alt -or
       $shot[2].Value -ne $shots[0].Groups[2].Value -or
       [int]$shot[4].Value -ne @(16,10,8)[$index] -or [int]$shot[5].Value -ne @(10,8,6)[$index]){
        throw "Wrong Wisp owner mesh, release or trail for object $id"
    }
    if([double]$d[3].Value -gt .4 -or [double]$d[4].Value -gt 4 -or [double]$d[5].Value -lt 6){
        throw "Wisp shell detached or too small at 720p: $($draws[$i].Value)"
    }
    $worst=[math]::Max($worst,[double]$d[4].Value)
    $smallest=[math]::Min($smallest,[double]$d[5].Value)
}
"PASS Wisp $arena / 6 spread, 2 tight, 3 grenades / worst gap $worst px / minimum projected width $smallest px / 11 forward trail origins"
