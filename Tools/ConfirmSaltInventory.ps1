#requires -Version 7.4
# Also runs offline against a completed TestLobby -Case SaltInventory log.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Log)
$ErrorActionPreference='Stop'
. "$PSScriptRoot/AssertBallisticContacts.ps1"
$text=Get-Content -LiteralPath $Log -Raw
if($text -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|ROOK skipped|Result=\{Fail'){
    throw "Error in $Log"
}
foreach($check in 'INVENTORY denied key=8 reason=Attackers only credits=6000 kit=0',
                  'INVENTORY denied key=7 reason=Defenders only credits=6000 kit=0',
                  'INVENTORY armor key=9 kit=1 credits=2650 armor=100',
                  'INVENTORY restored action=pulse','INVENTORY passed kits=9 live=18 base=1'){
    if(!$text.Contains($check)){throw "Missing $check in $Log"}
}
$kits='spark','wave','saltprism','skip','reach','fold','chime','knot','veil'
# Spark is equipped after purchasing Wave. Knot occupies the permanent third slot.
$keys='Two','Two','Three','Four','Five','Six','Seven','Three','Eight'
$balances=3300,3300,1250,4750,2700,4200,2900,6000,5300
$expected=foreach($i in 0..8){
    $name=$kits[$i]
    $spent=[int]($name -in 'chime','veil')
    if($text -notmatch "INVENTORY buy key=$($keys[$i]) kit=$i action=$name credits=$($balances[$i]) hands=1 view=1" -or
       !$text.Contains("INVENTORY live kit=$i action=$name primary=1 toggle=1 spent=$spent")){
        throw "Missing inventory or live proof for $name in $Log"
    }
    foreach($alt in 0..$spent){
        # Knife feedback stays on the held model. Require its two sound
        # events below, and reject any networked trace or impact.
        if($name -eq 'knot'){
            if($text -match 'PULSE_(RECV|CONTACT) action=knot\b'){throw 'Knife emitted a projectile cue'}
            continue
        }
        $kind=if($alt){'utility'}else{'trace'}
        $pattern="PULSE_RECV action=$name type=$kind style=$($i+9) alt=$alt distance=([\d.]+) contact=1 reduced=0"
        $lanes=[regex]::Matches($text,$pattern)
        $count=if($name -eq 'fold'){8}elseif($name -eq 'chime' -and $alt){2}else{1}
        if(!$spent){$count*=2}
        if($lanes.Count -ne $count){throw "Missing $kind or unexpected lane count for $name.$alt"}
        if($name -eq 'fold' -and @($lanes|ForEach-Object {$_.Groups[1].Value}|Sort-Object -Unique).Count -lt 2){
            throw "Fold resolved to identical distances"
        }
    }
    "$name.0"
    "$name.$spent"
}
$contacts=[regex]::Matches($text,'PULSE_CONTACT action=(\w+) chips=(\d) delay=([\d.]+)')
$compact=Test-BallisticContactFormat $text
$marks=[regex]::Matches($text,'PULSE_DRAW span=0 length=([\d.]+) path=([\d.]+) valid=1')
# Eight pellets per Fold shot. Each precision round has a bright ribbon
# and a dimmer sheath instead of a moving glint. Utilities emit no contact.
$ribbons=[regex]::Matches($text,'PULSE_DRAW span=1 length=([\d.]+) path=([\d.]+) valid=1')
if($contacts.Count -ne 29 -or $marks.Count -ne 25 -or $ribbons.Count -ne 8 -or
   [regex]::Matches($text,'PULSE_RECV action=').Count -ne 32 -or
   $text -match 'PULSE_DRAW .*valid=0|PULSE_CLEAR visible=[1-9]'){
    throw 'Unexpected contact or path geometry in Salt inventory'
}
foreach($ribbon in $ribbons){
    $length=[double]$ribbon.Groups[1].Value
    if($length -le 0 -or [math]::Abs($length-[double]$ribbon.Groups[2].Value) -gt .01){
        throw "Invalid precision ribbon $ribbon"
    }
}
foreach($effect in $contacts){
    $g=$effect.Groups
    $chips=if($g[1].Value -eq 'fold'){2}else{4}
    $delay=[double]$g[3].Value
    $instant=$g[1].Value -in 'saltprism','reach'
    if((!$compact -and [int]$g[2].Value -ne $chips) -or ($instant -and $delay -ne 0) -or
       (!$instant -and ($delay -lt .024 -or $delay -gt .062))){throw "Invalid contact $effect"}
}
foreach($mark in $marks){
    $length=[double]$mark.Groups[1].Value
    if($length -le 0 -or $length -gt $(if($compact){9}else{32}) -or $length -ge .5*[double]$mark.Groups[2].Value){throw "Invalid glint or sweep $mark"}
}
$expected+='pulse.0'
$heard=[regex]::Matches($text,'ACTION_SOUND source=\d+ local=1 action=(\w+) alt=(\d+) samples=([1-9]\d*)')
$order=($heard|ForEach-Object {$_.Groups[1].Value+'.'+$_.Groups[2].Value}) -join ','
if($order -cne ($expected -join ',')){throw "Wrong Salt inventory sound sequence $order"}
Write-Output "PASS 9 Salt kits, 2 side locks, armor, 18 live actions and base return. $order"
