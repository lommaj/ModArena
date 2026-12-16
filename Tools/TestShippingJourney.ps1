#requires -Version 7.4
# Exercise the normal Shipping setup, match, pause, return and quit paths.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$PackageRoot)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\ShippingWindow.ps1"
. "$PSScriptRoot\ShippingSolo.ps1"
$proof=New-ShippingProof $PackageRoot Journey
try{
    $player=Start-ShippingClient $proof Player
    Invoke-ShippingSolo $proof $player $proof.Report
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
"PASS Shipping solo, normal start, bot score, return to setup and quit. Report $($proof.Dir)\report.json"
