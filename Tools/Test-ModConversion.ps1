#requires -Version 7.4
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Bundle,
    [string]$ModsRoot=(Join-Path $PSScriptRoot '..\Mods'),
    [string]$ClientBundle,
    [string]$ClientModsRoot
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'ModConversion.ps1')
$server=Test-ArenaConversionFolder $Bundle $ModsRoot
if($ClientBundle){
    if(!$ClientModsRoot){$ClientModsRoot=$ModsRoot}
    $client=Test-ArenaConversionFolder $ClientBundle $ClientModsRoot
    foreach($key in 'order','rulesHash','switches','conversionHash'){
        if($server[$key] -cne $client[$key]){throw "Incompatible $key. Host expects $($server[$key]), client has $($client[$key])."}
    }
} elseif($ClientModsRoot){throw 'Set -ClientBundle when comparing two installations.'}
[pscustomobject]@{id=$server.id;rulesHash=$server.rulesHash;switches=$server.switches;conversionHash=$server.conversionHash;clientChecked=[bool]$ClientBundle}
