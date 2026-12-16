#requires -Version 7.4
# Keep the runner and the exact tested pair together. Never change the hashed Windows archive.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [Parameter(Mandatory)][string]$ServerBinary,
    [switch]$SourceRelease59
)
$ErrorActionPreference='Stop'
$job=(Resolve-Path -LiteralPath $PackageRoot).Path
$root=Split-Path $PSScriptRoot -Parent
$server=Get-Item -LiteralPath $ServerBinary
$client=Get-Item -LiteralPath "$job\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe"
if ($server.Name -ne 'ModArenaServer.exe' -or $server.Directory.Name -ne 'Win64') { throw 'Use the staged Win64 server.' }
$bundle="$job\SaltReview"
$launcher="$job\Play Salt Run Multiplayer.cmd"
if ((Test-Path -LiteralPath $bundle) -or (Test-Path -LiteralPath $launcher)) { throw 'Review already exists. Use a new package job.' }
$pair=[ordered]@{
    ServerBinary=$server.FullName
    ClientBinary=$client.FullName
    SourceRelease59=[bool]$SourceRelease59
}
$files=@('Tools\Start-SaltReview.ps1','Tools\TestLifecycle.ps1','Tools\TestModsHost.ps1','Tools\ModProfiles.ps1',
         'Mods\host.schema.json','Mods\manifest.schema.json','Mods\profile.schema.json','Mods\salt-host.json')
foreach($name in $files){
    if(!(Test-Path -LiteralPath "$root\$name" -PathType Leaf)){throw "Missing $name"}
}
foreach($sub in 'Tools','Mods','Intermediate'){
    New-Item -ItemType Directory -Path "$bundle\$sub" | Out-Null
}
foreach($name in $files){ Copy-Item -LiteralPath "$root\$name" -Destination "$bundle\$name" }
$pair | ConvertTo-Json | Set-Content -LiteralPath "$bundle\pair.json" -Encoding utf8
# The PowerShell 7 host used by Codex may be absent from Explorer's PATH.
$engine=Join-Path $PSHOME 'pwsh.exe'
if (!(Test-Path -LiteralPath $engine -PathType Leaf)) { throw "Missing $engine" }
$run='"'+$engine+'" -NoProfile -WindowStyle Hidden -File "%~dp0SaltReview\Tools\Start-SaltReview.ps1"'
# Exercise this exact wrapper with an offscreen client before offering the visible review.
$check=Join-Path $bundle 'Check.cmd'
@('@echo off',($run.Replace('%~dp0SaltReview\','%~dp0')+' -Render')) | Set-Content -LiteralPath $check -Encoding ascii
$result=Join-Path $bundle 'Check.log'
& $check *> $result
if ($LASTEXITCODE -or !(Select-String -SimpleMatch 'PASS. Lobby, Buy, Live, roster loss and replacement verified.' -LiteralPath $result -Quiet)) { throw "Offscreen review failed. See $bundle\Saved\Lifecycle." }
@('@echo off',$run) | Set-Content -LiteralPath $launcher -Encoding ascii
Write-Output "Ready $launcher"
