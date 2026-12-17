#requires -Version 7.4
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference='Stop'
$selection=Get-Content -Raw -LiteralPath "$PSScriptRoot\..\Saved\DesktopPair.json" | ConvertFrom-Json
if($selection.Snapshot -cnotmatch '^[a-zA-Z0-9]+$' -or $selection.Conversions -cne 'SALTRUN,RELAY,SURGE,CIRCUIT'){
    throw 'Select a verified desktop pair with all four conversions.'
}
$root="D:\MA\Linux59\$($selection.Snapshot)"
$stage="D:\MA\Linux59\Archive$($selection.Snapshot)"
$job=$selection.PackageRoot
$inputs=(Get-FileHash -LiteralPath "$root\inputs.txt").Hash.ToLowerInvariant()
if($selection.ImageTag -cne ('player-'+$inputs.Substring(0,12)) -or
   (Get-FileHash -LiteralPath "$stage\stage-complete.txt").Hash -ne $inputs -or
   (Get-Content -Raw -LiteralPath "$job\configuration.txt").Trim() -cne 'Shipping'){
    throw 'Refusing an unpaired release or non-player tag.'
}
$version=@(Get-Content -LiteralPath "$job\Project\Config\DefaultGame.ini" | Where-Object {$_ -clike 'ProjectVersion=*'})
if($version.Count -ne 1 -or $version[0] -cnotmatch '^ProjectVersion=(\d+\.\d+\.\d+)$'){throw 'Missing release version.'}
$release=$Matches[1]
$engine="$HOME\Epic Games\UE_5.9\Engine"
$ue=Get-Content -LiteralPath "$engine\Build\Build.version" -Raw | ConvertFrom-Json
if($ue.MajorVersion -ne 5 -or $ue.MinorVersion -ne 9 -or $ue.Changelist -ne 61469031){throw 'Unsupported UE network build.'}
if($Destination -notmatch '^[A-Za-z]:[\\/]' -or (Test-Path -LiteralPath $Destination)){
    throw 'Choose a new absolute folder on a local drive.'
}
& "$PSScriptRoot\TestPartyPair.ps1" -PackageRoot $job -ServerRoot $root -CheckArchive
& "$PSScriptRoot\NewPortableClient.ps1" -PackageRoot $job -VerifyOnly
$server=(Get-FileHash -LiteralPath "$stage\LinuxServer\ModArena\Binaries\Linux\ModArenaServer").Hash.ToLowerInvariant()
$client="$job\ModArena-Windows.zip"
$zipHash=(Get-Content -Raw -LiteralPath "$client.sha256").Substring(0,64).ToLowerInvariant()
& "$engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" -I -B "$PSScriptRoot\NewPortableHost.py" `
    $Destination $inputs $release $server $client $zipHash
if($LASTEXITCODE){throw 'Offline host export failed. No release promoted.'}
