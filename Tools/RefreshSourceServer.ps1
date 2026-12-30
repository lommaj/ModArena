#requires -Version 7.4
# Reuse the expensive source-engine object files. Keep the earlier staged releases intact.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Snapshot,[Parameter(Mandatory)][string]$PackageRoot,
      [string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$work=(Resolve-Path -LiteralPath $Snapshot).Path
$job=(Resolve-Path -LiteralPath $PackageRoot).Path
$src="$job\Project"
if($work -notmatch '^(D:\\MA|C:\\MA-Work)\\\d{6}-\d{6}$' -or !(Test-Path "$work\inputs.txt") -or
    !(Test-Path "$work\Source\ModArenaServer.Target.cs") -or !(Test-Path "$job\archive-sha256.txt") -or
    !(Test-Path "$src\Binaries\Win64\UnrealEditor-ModArena.dll")){throw 'Expected a server job and a packaged game snapshot'}
$inputs=@('ModArena.uproject','Config','Content','Source','Mods')
$files=@($inputs | ForEach-Object {Get-ChildItem -LiteralPath "$src\$_" -File -Recurse})
$original=Get-Content -LiteralPath "$job\arena-snapshot.txt"
$actual=@($files | ForEach-Object {"$((Get-FileHash -LiteralPath $_.FullName).Hash) $([io.path]::GetRelativePath($job,$_.FullName))"})
if(Compare-Object $original $actual){throw 'Packaged input hashes changed. Package a fresh client first.'}
$backup=New-Item -ItemType Directory -Path "$work\Prior\$(Get-Date -Format yyyyMMdd-HHmmss)"
foreach($part in $inputs){
    foreach($file in Get-ChildItem -LiteralPath "$work\$part" -File -Recurse){
        $path=[IO.Path]::GetRelativePath($work,$file.FullName)
        if(!(Test-Path -LiteralPath "$src\$path" -PathType Leaf)){throw "Removed file $path. Start a clean build."}
    }
}
foreach($part in @('inputs.txt')+$inputs){
    Copy-Item -LiteralPath "$work\$part" -Destination $backup.FullName -Recurse
}
foreach($file in $files){
    $path=[IO.Path]::GetRelativePath($src,$file.FullName)
    $dest=Join-Path $work $path
    if(!(Test-Path -LiteralPath $dest) -or (Get-FileHash -LiteralPath $file.FullName).Hash -ne (Get-FileHash -LiteralPath $dest).Hash){
        [void][IO.Directory]::CreateDirectory((Split-Path -Parent $dest))
        Copy-Item -LiteralPath $file.FullName -Destination $dest -Force
        # An edit made during a previous compile may predate its output object.
        if($path -like 'Source\*'){[IO.File]::SetLastWriteTimeUtc($dest,[DateTime]::UtcNow)}
    }
}
$priorCook="$work\Saved\Cooked\WindowsServer"
if(Test-Path -LiteralPath $priorCook){
    $resolved=(Resolve-Path -LiteralPath $priorCook).Path
    if($resolved -ne $priorCook -or (Get-Item -LiteralPath $resolved).LinkType -or !$backup.FullName.StartsWith("$work\Prior\")){throw 'Unexpected cook location'}
    Move-Item -LiteralPath $resolved -Destination $backup.FullName
}
Copy-Item -LiteralPath "$job\arena-snapshot.txt" -Destination "$work\inputs.txt" -Force
Copy-Item -LiteralPath "$job\arena-snapshot.txt" -Destination "$src\inputs.txt" -Force
Write-Output "Previous inputs and cook preserved in $($backup.FullName)"
& "$PSScriptRoot\BuildSourceServer.ps1" -Resume $work -Parallel 4
$env:TMP=$env:TEMP="$job\Temp"
& "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$src\ModArena.uproject" -run=Cook -SkipZenStore -TargetPlatform=WindowsServer -Map=/Engine/Maps/Entry -unattended -nop4 -nosound -nullrhi -NoLiveCoding -NoSplash "-AbsLog=$job\ServerCook.log" *> "$job\ServerConsole.log"
if($LASTEXITCODE){throw "Failed to cook server. Check $job\ServerCook.log"}
& "$PSScriptRoot\StageSourceServer.ps1" -Snapshot $work -CookRoot $job
