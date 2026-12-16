#requires -Version 7.4
# Exercise the preflight on copies, without launching Unreal or touching the installed profiles.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$src=Join-Path $PSScriptRoot '..\Mods'
$tool=Join-Path $PSScriptRoot 'TestModsHost.ps1'
$temp=New-TemporaryFile
$client=New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ("ModArena-Client-"+[guid]::NewGuid()))
$files=@('Foundry.mod.json','Foundry.ini','Orbit.mod.json','Orbit.ini','Surge.mod.json','Surge.ini')
function Assert-ArenaRejection([string]$Reason) {
    try { & $tool -Config $temp.FullName -ClientModsRoot $client.FullName | Out-Null }
    catch {
        if(!$_.Exception.Message.Contains($Reason)){throw}
        Write-Output "Expected failure confirmed ($Reason)"
        return
    }
    throw "Preflight did not reject $Reason"
}
function Save-ArenaHostCase([scriptblock]$Change){
    $settings=Get-Content (Join-Path $src 'local-host.json') -Raw | ConvertFrom-Json
    & $Change $settings
    $settings | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $temp.FullName
}
try {
    foreach($file in $files){Copy-Item (Join-Path $src $file) -Destination $client.FullName}
    $salt=@(& $tool -Config (Join-Path $src 'salt-host.json') -ClientModsRoot $client.FullName)
    if($salt.Count -ne 2 -or $salt[0].HostOptions[0] -ne '/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Profile=Foundry' -or
       $salt[1].HostOptions[0] -ne '/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Profile=Foundry' -or
       $salt[0].JoinURL -ne "127.0.0.1:17889?ArenaRulesHash=$($salt[0].RulesHash)"){throw 'Salt Run rotation mismatch'}
    Save-ArenaHostCase {param($c) $c.rotation[0].arena='Saltworks';$c.maxPlayers=1}
    Assert-ArenaRejection 'both teams'
    Save-ArenaHostCase {param($c) $c.rotation[2].arena='Saltworks'}
    Assert-ArenaRejection 'requires Conduit'
    Save-ArenaHostCase {}
    $checks=@(& $tool -Config $temp.FullName -ClientModsRoot $client.FullName)
    if ($checks.Count -ne 3 -or $checks[2].Arena -ne 'Conduit' -or $checks[2].RulesHash -ne 'da1523ef623e79943492feb67becaf0d') {
        throw 'The trusted Surge runtime baseline changed. Verify against a fresh -SurgeTest log before updating the test.'
    }
    Write-Output 'All three host profiles match a separate client copy.'
    Save-ArenaHostCase {param($s) $s.maxPlayers=0}
    Assert-ArenaRejection 'Invalid configuration'
    Save-ArenaHostCase {param($s) $s.rotation[1].arena='BadArena'}
    Assert-ArenaRejection 'Invalid configuration'
    Save-ArenaHostCase {param($s) $s.required.Orbit='2.0.0'}
    Assert-ArenaRejection 'Wrong version'
    Save-ArenaHostCase {param($s) $s.required.PSObject.Properties.Remove('Foundry')}
    Assert-ArenaRejection 'Pin Foundry'
    Save-ArenaHostCase {}
    $ini=Join-Path $client.FullName 'Surge.ini'
    (Get-Content $ini -Raw).Replace('Speed=1075','Speed=1076') | Set-Content $ini
    Assert-ArenaRejection 'Profile mismatch'
    '[Arena]','Speed=invalid' | Set-Content $ini
    Assert-ArenaRejection 'Invalid numeric rule'
    Remove-Item -LiteralPath $ini
    Assert-ArenaRejection 'Missing rules'
    $cycle=Join-Path $client.FullName 'Foundry.mod.json'
    $bad=Get-Content $cycle -Raw | ConvertFrom-Json
    $bad.dependencies=@(@{id='Orbit';version='1.0.0'})
    $bad | ConvertTo-Json -Depth 4 | Set-Content $cycle
    Assert-ArenaRejection 'Dependency cycle'
} finally {
    foreach($file in $files){
        $path=Join-Path $client.FullName $file
        if(Test-Path -LiteralPath $path){Remove-Item -LiteralPath $path}
    }
    Remove-Item -LiteralPath $temp.FullName
    Remove-Item -LiteralPath $client.FullName
}
