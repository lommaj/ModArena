#requires -Version 7.4
# Two cooked Development clients and a dedicated server built from the same snapshot.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [ValidateSet('All','Reload','Throw','Delay')][string]$Case='All',
    [ValidateRange(1024,65532)][int]$Port=18620,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
$job=(Resolve-Path -LiteralPath $PackageRoot).Path
if((Get-Content -Raw -LiteralPath "$job\configuration.txt").Trim() -ne 'Development'){
    throw 'Use a Development job from PackageWindows.ps1 for the scripted multiplayer tests.'
}
$win="$job\Archive\Windows"
$game="$win\ModArena"
$exe="$game\Binaries\Win64\ModArena.exe"
$project="$job\Project\ModArena.uproject"
$server="$job\Project\Binaries\Win64\UnrealEditor-ModArena.dll"
$hashes=Get-Content -LiteralPath "$job\archive-sha256.txt"
foreach($file in @((Get-Item -LiteralPath $exe)) + @(Get-ChildItem -LiteralPath "$game\Content\Paks" -File)){
    $path=[IO.Path]::GetRelativePath($job,$file.FullName)
    if("$((Get-FileHash -LiteralPath $file.FullName).Hash) $path" -notin $hashes){throw "Package mismatch $path"}
}
$assets=Get-Content -LiteralPath "$win\Manifest_UFSFiles_Win64.txt"
foreach($name in 'Wave','Skip','Chime','Reach','SaltPrism','Spark','Veil'){
    foreach($part in 'Mag','Open'){
        $asset="ModArena/Content/Pickups/Armory/Reloads/SM_$($name)_$part.uasset"
        if(!($assets -match ('^'+[regex]::Escape($asset)+'(\s|$)'))){throw "Missing cooked mesh $asset"}
    }
}
$inputs=Get-Content -LiteralPath "$job\arena-snapshot.txt"
foreach($file in Get-ChildItem -LiteralPath "$job\Project\Source" -Recurse -File){
    $path=[IO.Path]::GetRelativePath($job,$file.FullName)
    if("$((Get-FileHash -LiteralPath $file.FullName).Hash) $path" -notin $inputs){throw "Source mismatch $path"}
}
Write-Output "Package $job"
Write-Output "Client $((Get-FileHash -LiteralPath $exe).Hash)"
Write-Output "Server module $((Get-FileHash -LiteralPath $server).Hash)"
$pair=@{Mode='SALTRUN';Arena='Saltworks';ClientBinary=$exe;SaltServerProject=$project;RenderSalt=$true;EngineRoot=$EngineRoot}
if($Case -in 'All','Reload'){ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Port $Port -SaltReloads }
if($Case -in 'All','Throw'){ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Port ($Port+1) -SaltThrows }
if($Case -in 'All','Delay'){ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Port ($Port+2) -SaltThrows -ThrowDelay }
