#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$OutputRoot="$HOME\ArenaPackages",
    [string]$Resume,
    [string]$Refresh,
    [switch]$SkipTests
)
$ErrorActionPreference='Stop'
$live=Split-Path $PSScriptRoot -Parent
$uat=Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
if(!(Test-Path -LiteralPath $uat)){throw "RunUAT not found at $uat"}
$inputs=@('ModArena.uproject','Config','Source','Content','Mods')
if($Resume -or $Refresh){
    if($Resume -and $Refresh){throw 'Choose either -Resume or -Refresh.'}
    $job=(Resolve-Path -LiteralPath ($Resume ? $Resume : $Refresh)).Path
    if(!(Test-Path -LiteralPath "$job\arena-snapshot.txt" -PathType Leaf) -or !(Test-Path "$job\Project\ModArena.uproject")){
        throw 'Expected a dated job created by PackageWindows.ps1.'
    }
    if($Refresh){
        # Refuse stale inputs instead of deleting files from the working copy.
        foreach($entry in $inputs){
            foreach($file in Get-ChildItem -LiteralPath "$job\Project\$entry" -File -Recurse){
                $relative=[io.path]::GetRelativePath("$job\Project",$file.FullName)
                if(!(Test-Path -LiteralPath "$live\$relative" -PathType Leaf)){
                    throw "Removed input $relative. Use a new job."
                }
            }
        }
        $backup="$job\Prior\$(Get-Date -Format 'yyyyMMdd-HHmmss')"
        New-Item -ItemType Directory -Path "$backup\Project" | Out-Null
        foreach($entry in $inputs){
            Copy-Item -LiteralPath "$job\Project\$entry" -Destination "$backup\Project" -Recurse
        }
        foreach($item in @('Archive','arena-snapshot.txt','archive-sha256.txt','EditorBuild.log','BuildCookRun.log')){
            if(Test-Path -LiteralPath "$job\$item"){
                Copy-Item -LiteralPath "$job\$item" -Destination $backup -Recurse
            }
        }
        Write-Output "Prior inputs and archive preserved in $backup"
    }
} else {
    $job=Join-Path ([IO.Path]::GetFullPath($OutputRoot,$PWD.Path)) (Get-Date -Format 'yyyyMMdd-HHmmss')
    New-Item -ItemType Directory -Path "$job\Project" | Out-Null
}
if(!$Resume){
    foreach($entry in $inputs){
        Copy-Item -LiteralPath (Join-Path $live $entry) -Destination "$job\Project" -Recurse -Force
    }
    if($Refresh){
        # Copy-Item preserves timestamps. A file edited during a previous
        # compile can predate the object made from the older snapshot.
        # Invalidate project code on refresh, including prior failed builds.
        $stamp=[DateTime]::UtcNow
        foreach($file in Get-ChildItem -LiteralPath "$job\Project\Source" -File -Recurse){
            $file.LastWriteTimeUtc=$stamp
        }
    }
    foreach($model in 'Manny','Quinn'){
        if(!(Test-Path -LiteralPath "$job\Project\Content\Characters\Mannequins\Meshes\SKM_$($model)_Simple.uasset")){
            throw "Missing $model. Restore the template content before packaging."
        }
    }
    # Collect assets loaded by runtime paths and absent from the Entry map references.
    Add-Content -LiteralPath "$job\Project\Config\DefaultGame.ini" -Value @'

[/Script/UnrealEd.ProjectPackagingSettings]
+DirectoriesToAlwaysCook=(Path="/Game/Environment/Common")
+DirectoriesToAlwaysCook=(Path="/Game/Characters/Mannequins/Anims/Unarmed")
+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")
+DirectoriesToAlwaysCook=(Path="/Engine/EngineSky/VolumetricClouds")
+DirectoriesToAlwaysCook=(Path="/Engine/EngineDebugMaterials")
'@
    if(Test-Path -LiteralPath "$job\Project\Content\Rigs" -PathType Container){
        Add-Content -LiteralPath "$job\Project\Config\DefaultGame.ini" -Value '+DirectoriesToAlwaysCook=(Path="/Game/Rigs")'
    }
    $inputs | ForEach-Object {Get-ChildItem -LiteralPath "$job\Project\$_" -Recurse -File} | Sort-Object FullName | ForEach-Object {
        "$((Get-FileHash $_.FullName).Hash) $([io.path]::GetRelativePath($job,$_.FullName))"
    } | Set-Content "$job\arena-snapshot.txt"
}
$project="$job\Project\ModArena.uproject"
$oldTemp=$env:TEMP
$oldTmp=$env:TMP
$env:TMP=$env:TEMP=(New-Item -ItemType Directory -Force "$job\Temp").FullName
$log="$job\BuildCookRun.log"
Write-Output "Packaging $project. See $log"
Push-Location "$job\Project"
try {
    $build=Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
    & $build ModArenaEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE "-UbaRootDir=$job\UBA" -MaxParallelActions=6 *> "$job\EditorBuild.log"
    if($LASTEXITCODE -ne 0){ Get-Content "$job\EditorBuild.log" -Tail 15; throw "Snapshot editor build failed. See $job\EditorBuild.log" }
    & $uat BuildCookRun -skipbuildeditor "-project=$project" -installed -platform=Win64 -clientconfig=Development -build -cook -stage -pak -iostore -package -archive "-archivedirectory=$job\Archive" "-map=/Engine/Maps/Entry" -unattended -noP4 -utf8output -NoCompileUAT "-ubtargs=-UbaRootDir=$job\UBA -MaxParallelActions=6 -NoHotReloadFromIDE -WaitMutex" *> $log
    if($LASTEXITCODE -ne 0){Get-Content $log -Tail 18; throw "UAT failed ($LASTEXITCODE). See $log"}
} finally {
    Pop-Location
    $env:TEMP=$oldTemp
    $env:TMP=$oldTmp
}
$binary=(Get-ChildItem "$job\Archive" -Recurse -File -Filter ModArena.exe | Where-Object {$_.Directory.Name -eq 'Win64'} | Select-Object -First 1)
if(!$binary){throw "Game executable missing in $job\Archive"}
$gameRoot=$binary.Directory.Parent.Parent.FullName
$mods=New-Item -ItemType Directory -Force (Join-Path $gameRoot 'Mods')
foreach($name in 'Foundry','Orbit','Surge'){
    foreach($ext in '.mod.json','.ini'){
        Copy-Item -LiteralPath "$job\Project\Mods\$name$ext" -Destination $mods.FullName
    }
}
$fort=New-Item -ItemType Directory -Force (Join-Path $mods.FullName 'Fortress')
foreach($map in 'Sunlock','Cableworks'){
    Copy-Item -LiteralPath "$job\Project\Mods\Fortress\$map.map.json" -Destination $fort.FullName
}
$windows=Split-Path -Parent $gameRoot
if(!(Test-Path -LiteralPath "$windows\ModArena.exe")){throw 'Missing Windows bootstrap executable'}
$entries=[ordered]@{
    'Play ModArena'='ArenaMode?Arena=PumpHouse?Profile=Foundry?Front=Setup'
    'Play Private'='ArenaMode?Arena=PumpHouse?Profile=Foundry?Front=Setup'
    'Play Spillway'='ArenaMode?Arena=Spillway?Profile=Orbit'
    'Play Surge'='SurgeMode?Profile=Surge'
    'Play Sunlock'='RelayMode?Arena=Sunlock?Mode=CTF?Profile=Foundry'
    'Play Cableworks'='RelayMode?Arena=Cableworks?Mode=CTF?Profile=Foundry'
    'Play Salt Run'='SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Profile=Foundry'
    'Open Lab'='GoreLab'
}
# The standard launch is restricted to loopback. The separate LAN client
# picks its own network interface and does not offer the hosting action.
$localOptions=' -LocalSession -MULTIHOME=127.0.0.1 -port=17866'
foreach($entry in $entries.GetEnumerator()){
    $command='start "" "%~dp0ModArena.exe" "/Engine/Maps/Entry?game=/Script/ModArena.'+$entry.Value+'" -windowed -ResX=1440 -ResY=810 -NoSplash'
    if($entry.Key -eq 'Play ModArena'){$command+=$localOptions}
    if($entry.Key -eq 'Play Private'){$command+=' -PrivateClient'}
    @('@echo off',$command) | Set-Content -LiteralPath "$windows\$($entry.Key).cmd" -Encoding ascii
}
$launcher4K='start "" "%~dp0Archive\Windows\ModArena.exe" "/Engine/Maps/Entry?game=/Script/ModArena.'+$entries['Play ModArena']+'" -windowed -ResX=3840 -ResY=2160 -NoSplash'
@('@echo off',($launcher4K+$localOptions)) | Set-Content -LiteralPath "$job\Play ModArena 4K.cmd" -Encoding ascii
Get-ChildItem -LiteralPath $windows -File -Recurse | Sort-Object FullName | ForEach-Object {
    "$((Get-FileHash -LiteralPath $_.FullName).Hash) $([io.path]::GetRelativePath($job,$_.FullName))"
} | Set-Content "$job\archive-sha256.txt"
Write-Output "Packaged $($binary.FullName)"
if(!$SkipTests){ & "$PSScriptRoot\PackageVerify.ps1" -JobRoot $job }
