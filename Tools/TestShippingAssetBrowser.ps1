#requires -Version 7.4
# Exercise the shipping Play menu on a private desktop. Rendering and selection
# details are tested separately by ModArena.QA.AssetBrowserReview and AssetSweep.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$PackageRoot)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\ShippingWindow.ps1"
$proof=New-ShippingProof $PackageRoot AssetBrowser
try{
    $player=Start-ShippingClient $proof Player
    Send-ShippingKeys $proof $player F8
    Wait-ShippingStep $proof 2500
    # In Play, Up from the first row followed by Enter quits. The open
    # browser must consume that sequence and leave the game running.
    Send-ShippingKeys $proof $player Up,Enter
    Wait-ShippingStep $proof 1500
    if(!$player.UI.Find()){throw 'Browser did not keep focus on the first selection'}
    Send-ShippingKeys $proof $player Down,Right,Escape
    Wait-ShippingStep $proof 800
    Send-ShippingKeys $proof $player F8
    Wait-ShippingStep $proof 1500
    Send-ShippingKeys $proof $player Left,F8
    # The same Up and Enter sequence must now reach Play and quit cleanly.
    Exit-ShippingSetup $proof $player
    if($player.Report.sockets.Count){throw 'Unexpected network binding in the asset browser'}
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
"PASS Shipping browser input, Escape, reopen, F8 and clean exit. Report $($proof.Dir)\report.json"
