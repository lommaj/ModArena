#requires -Version 7.4
[CmdletBinding()]
param([string]$EngineRoot='C:\MA-Work\UE59',[string]$JobRoot='C:\MA-Work',[string]$Resume,[switch]$SnapshotOnly,[ValidateRange(1,24)][int]$Parallel=12)
$ErrorActionPreference='Stop'
$source=Split-Path $PSScriptRoot -Parent
$build=Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
if(!(Test-Path -LiteralPath $build) -or (Test-Path -LiteralPath "$EngineRoot\Engine\Build\InstalledBuild.txt")){throw 'Expected the UE 5.9 source checkout'}
$version=Get-Content "$EngineRoot\Engine\Build\Build.version" -Raw | ConvertFrom-Json
if($version.MajorVersion -ne 5 -or $version.MinorVersion -ne 9){throw 'Check the source engine version'}
if(!$Resume){
    & "$PSScriptRoot\LargeArt.ps1"
    $work=Join-Path $JobRoot (Get-Date -Format 'yyMMdd-HHmmss')
    New-Item -ItemType Directory -Path $work | Out-Null
    foreach($inputName in 'ModArena.uproject','Config','Content','Source','Mods'){
        Copy-Item -LiteralPath "$source\$inputName" -Destination $work -Recurse
    }
    Get-ChildItem -LiteralPath "$work\Source","$work\Config","$work\Mods" -Recurse -File |
        Get-FileHash | ForEach-Object {"$($_.Hash) $([IO.Path]::GetRelativePath($work,$_.Path))"} | Set-Content "$work\inputs.txt"
}else{
    $work=(Resolve-Path -LiteralPath $Resume).Path
    if(!(Test-Path -LiteralPath "$work\inputs.txt") -or !(Test-Path -LiteralPath "$work\Source\ModArenaServer.Target.cs")){throw 'Expected a server snapshot.'}
}
if($SnapshotOnly){Write-Output $work; return}
Write-Output "Building snapshot $work"
$log="$work\ServerBuild-$(Get-Date -Format 'yyyyMMdd-HHmmss').log"
& $build ModArenaServer Win64 Development "-Project=$work\ModArena.uproject" -WaitMutex -NoHotReloadFromIDE -UBADisableRemote "-MaxParallelActions=$Parallel" "-UbaRootDir=$JobRoot\UBA" *> $log
$result=$LASTEXITCODE
Get-Content -LiteralPath $log -Tail 10
if($result -ne 0 -or !(Test-Path -LiteralPath "$work\Binaries\Win64\ModArenaServer.exe")){throw "Server build unsuccessful. Inspect $log"}
Write-Output "Built $work\Binaries\Win64\ModArenaServer.exe"
