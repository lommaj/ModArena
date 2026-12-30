#requires -Version 7.4
# Offline preflight. Returns data and launch arguments, and never starts a listener.
[CmdletBinding()]
param(
    [string]$Config=(Join-Path $PSScriptRoot '..\Mods\local-host.json'),
    [string]$ModsRoot=(Join-Path $PSScriptRoot '..\Mods'),
    [string]$ClientModsRoot
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'ModProfiles.ps1')
$settings=Read-ArenaDescriptor $Config $hostSchema
$pins=@{}
foreach($pin in $settings.required.GetEnumerator()){
    if($pins.ContainsKey($pin.Key)){throw "Duplicate ID $($pin.Key)"}
    $pins[$pin.Key]=$pin.Value
}
$used=@{}
$index=0
$outputs=foreach($round in $settings.rotation){
    ++$index
    $server=Resolve-ArenaProfile $ModsRoot $round.profile $pins
    foreach($name in $server.Names){$used[$name]=$true}
    if($ClientModsRoot){
        $client=Resolve-ArenaProfile $ClientModsRoot $round.profile $pins
        if($server.Order -cne $client.Order -or $server.Hash -cne $client.Hash){
            throw "Profile mismatch for $($round.profile). Install the host's pinned files. Expected $($server.Order) $($server.Hash), found $($client.Order) $($client.Hash)."
        }
    }
    $layout=$round.arena
    # Sunlock and Cableworks are gone. A saved rotation that still names one runs 2Fort.
    if($layout -in 'Sunlock','Cableworks'){$layout=$round.arena='2Fort'}
    $mode='ArenaMode'
    if($layout -eq 'Saltworks'){
        if($round.profile -eq 'Surge'){throw 'The Surge conversion requires Conduit.'}
        if($settings.maxPlayers -lt 2){throw 'Salt Run needs room for both teams.'}
        $mode='SaltRunMode'
    }
    if($layout -in '2Fort','Well'){
        if($round.profile -eq 'Surge'){throw 'The Surge conversion requires Conduit.'}
        $mode='RelayMode'
    }
    if($layout -eq 'Conduit'){
        if($round.profile -ne 'Surge'){throw 'Conduit requires the Surge profile.'}
        $mode='SurgeMode'
        $layout='Foundry'
    }
    $url="/Engine/Maps/Entry?game=/Script/ModArena.${mode}?Arena=${layout}?Profile=$($round.profile)"
    [pscustomobject]@{
        Round=$index
        Arena=$round.arena
        Profiles=$server.Order
        RulesHash=$server.Hash
        HostOptions=@($url,'-server','-MULTIHOME=127.0.0.1',"-port=$($settings.port)","-ArenaMaxPlayers=$($settings.maxPlayers)","-RequireProfileHash=$($server.Hash)")
        JoinURL="127.0.0.1:$($settings.port)?ArenaRulesHash=$($server.Hash)"
    }
}
foreach($id in $pins.Keys){if(!$used.ContainsKey($id)){throw "Remove unused host pin $id or reference it in the rotation."}}
$outputs
