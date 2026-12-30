#requires -Version 7.4
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Snapshot,[Parameter(Mandatory)][string]$CookRoot,[string]$EngineRoot='C:\MA-Work\UE59',[switch]$PrepareOnly)
$ErrorActionPreference='Stop'
$work=(Resolve-Path -LiteralPath $Snapshot).Path
$job=(Resolve-Path -LiteralPath $CookRoot).Path
if(!(Test-Path "$work\inputs.txt") -or !(Test-Path "$work\Source\ModArenaServer.Target.cs") -or
   (Get-FileHash "$work\inputs.txt").Hash -ne (Get-FileHash "$job\Project\inputs.txt").Hash){throw 'Snapshot does not match server cook'}
$source="$job\Project\Saved\Cooked\WindowsServer"
if(!(Test-Path "$source\Engine\Content\Maps\Entry.umap")){throw 'Missing server entry map'}
$target="$work\Saved\Cooked\WindowsServer"
if(!(Test-Path $target)){
    New-Item -ItemType Directory -Force -Path "$work\Saved\Cooked" |Out-Null
    Copy-Item -LiteralPath $source -Destination $target -Recurse
}
foreach($file in Get-ChildItem -LiteralPath $source -File -Recurse){
    $dest=Join-Path $target ([IO.Path]::GetRelativePath($source,$file.FullName))
    if(!(Test-Path -LiteralPath $dest) -or (Get-Item -LiteralPath $dest).Length -ne $file.Length){throw "Missing or stale file $dest"}
}
if($PrepareOnly){Write-Output "Prepared server content for $work";return}
if(!(Test-Path "$work\Binaries\Win64\ModArenaServer.exe")){throw 'Compile the server executable first.'}
$archive=Join-Path $work ("Server-"+(Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $archive|Out-Null
$log="$archive\Stage.log"
& "$EngineRoot\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$work\ModArena.uproject" -server -noclient -serverplatform=Win64 -serverconfig=Development -skipbuild -skipbuildeditor -skipcook -skipiostore -stage -archive "-archivedirectory=$archive" -unattended -nop4 -utf8output *> $log
if($LASTEXITCODE){Get-Content $log -Tail 12;throw "Check $log"}
$binary=Get-ChildItem $archive -Filter 'ModArenaServer.exe' -Recurse -File|Where-Object {$_.Directory.Name -eq 'Win64'}|Select-Object -First 1
if(!$binary){throw 'Missing staged server executable'}
$root=$binary.Directory.Parent.Parent.FullName
$mods=New-Item -ItemType Directory -Path "$root\Mods" -Force
foreach($id in 'Foundry','Orbit','Surge'){
    foreach($suffix in '.mod.json','.ini'){Copy-Item -LiteralPath "$work\Mods\$id$suffix" -Destination $mods.FullName}
}
Copy-Item -LiteralPath "$work\Mods\Fortress" -Destination $mods.FullName -Recurse
Write-Output "Staged $($binary.FullName)"
