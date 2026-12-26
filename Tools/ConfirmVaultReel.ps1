#requires -Version 7.4
# Cross-check the authority, replicated load state and actual rendered parts.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Server,
    [Parameter(Mandatory)][string]$Client,
    [Parameter(Mandatory)][hashtable]$Poses,
    [switch]$Reduced
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
if($Server -notmatch '(?s)REMOTE pickup slot=2 before=0 after=24 pad=1\b.*REMOTE input Three down.*REMOTE input Three up.*REMOTE input LMB down.*REMOTE accepted n=1 [^\r\n]+ alt=0 cells=1 ammo=23\b.*REMOTE input LMB up.*REMOTE input RMB down.*REMOTE accepted n=2 [^\r\n]+ alt=1 cells=5 ammo=20\b.*REMOTE input RMB up'){
    throw 'Expected a pad grant, slot selection and two accepted Vault inputs in order'
}
if($Client -notmatch '(?s)ACTION_SOUND source=\d+ local=0 action=vault alt=0 .*ACTION_SOUND source=\d+ local=0 action=vault alt=1 '){
    throw 'Missing replicated Vault action or wrong alternate'
}
$meters=[regex]::Matches($Client,'REMOTE vault f=(\d+) count=(\d+) release=([01]) collar=([-\d.]+)')
$atlases=[regex]::Matches($Client,'REMOTE atlas f=(\d+) body=(\d+) rotor=(\d+)')
if($atlases.Count -ne $Poses.Count){throw 'Missing remote texture evidence'}
if($meters.Count -ne $Poses.Count){throw 'Meter samples missing'}
$ordered=@($Poses.Values|Sort-Object {[int]$_.f})
$steps=[Collections.Generic.List[string]]::new()
$last=0.
$firstTurn=$secondTurn=$false
for($i=0;$i -lt $meters.Count;++$i){
    $m=$meters[$i].Groups
    $maps=$atlases[$i].Groups
    if([int]$maps[1].Value -ne $i -or [int]$maps[2].Value -lt 1024 -or [int]$maps[3].Value -lt 1024){
        throw "Missing close-range detail at $i"
    }
    $cells=[int]$m[2].Value
    $release=[int]$m[3].Value
    $angle=[double]$m[4].Value
    $signal=[double[]]$ordered[$i].signal.Split(',')
    if([int]$m[1].Value -ne $i -or $signal.Count -ne 3 -or $signal[0] -ne $cells -or $signal[1] -ne 0 -or $signal[2] -ne 0){
        throw "Meter material diverged at $i"
    }
    $step="$cells/$release"
    if(!$steps.Count -or $steps[-1] -cne $step){$steps.Add($step)}
    if($angle -lt $last-.02 -or $angle -gt 120.02 -or ($Reduced -and [Math]::Abs($angle) -gt .02)){
        throw "Unexpected collar angle $angle at $i"
    }
    if($angle -gt .02 -and $angle -lt 59.98){$firstTurn=$true}
    if($angle -gt 60.02 -and $angle -lt 119.98){$secondTurn=$true}
    $last=$angle
}
if(($steps -join ',') -cne '0/0,1/1,0/0,1/0,2/0,3/0,4/0,5/1,0/0'){throw "Incomplete hold or recovery: $steps"}
if(!$Reduced -and (!$firstTurn -or !$secondTurn -or $last -lt 119.98)){throw 'Both collar moves must be visible and finish'}
$last
