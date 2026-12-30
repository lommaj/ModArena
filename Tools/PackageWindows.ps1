#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$OutputRoot='C:\MA-Work\ArenaPackages',
    [string]$Resume,
    [string]$Refresh,
    [ValidateRange(1,24)][int]$Parallel=6,
    [switch]$SkipTests, # Retained for existing build commands.
    [switch]$RunDevelopmentProbes,
    [ValidateSet('Development','Shipping')][string]$Configuration='Development'
)
$ErrorActionPreference='Stop'
$shipping=$Configuration -eq 'Shipping'
$Configuration=if($shipping){'Shipping'}else{'Development'}
if($RunDevelopmentProbes -and ($SkipTests -or $shipping)){
    throw 'Use -RunDevelopmentProbes with Development only, without -SkipTests.'
}
$live=Split-Path $PSScriptRoot -Parent
$uat=Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
if(!(Test-Path -LiteralPath $uat)){throw "RunUAT not found at $uat"}
$inputs=@('ModArena.uproject','Config','Source','Content','Mods')
if(!$Resume){& "$PSScriptRoot\LargeArt.ps1" -ContentRoot "$live\Content"}
if($Resume -or $Refresh){
    if($Resume -and $Refresh){throw 'Choose either -Resume or -Refresh.'}
    $job=(Resolve-Path -LiteralPath ($Resume ? $Resume : $Refresh)).Path
    if(!(Test-Path -LiteralPath "$job\arena-snapshot.txt" -PathType Leaf) -or !(Test-Path "$job\Project\ModArena.uproject")){
        throw 'Expected a dated job created by PackageWindows.ps1.'
    }
    # Original jobs predate the marker and were always Development builds.
    $existing=if(Test-Path -LiteralPath "$job\configuration.txt"){
        (Get-Content -LiteralPath "$job\configuration.txt" -Raw).Trim()
    }else{'Development'}
    if($existing -ne $Configuration){throw "Cannot reuse $existing job as $Configuration. Start a new job."}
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
    $base=[IO.Path]::GetFullPath($OutputRoot,$PWD.Path)
    if($shipping){$base=Join-Path $base 'Shipping'}
    $job=Join-Path $base (Get-Date -Format 'yyyyMMdd-HHmmss')
    New-Item -ItemType Directory -Path "$job\Project" | Out-Null
    $Configuration | Set-Content -LiteralPath "$job\configuration.txt"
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
+DirectoriesToAlwaysCook=(Path="/Game/Characters/Mannequins")
+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")
+DirectoriesToAlwaysCook=(Path="/Engine/EngineSky/VolumetricClouds")
+DirectoriesToAlwaysCook=(Path="/Engine/EngineDebugMaterials")
'@
    if(Test-Path -LiteralPath "$job\Project\Content\Rigs" -PathType Container){
        Add-Content -LiteralPath "$job\Project\Config\DefaultGame.ini" -Value '+DirectoriesToAlwaysCook=(Path="/Game/Rigs")'
    }
    if($shipping){
        # Stock Shipping ignores map URLs on the command line. Enter setup
        # even when players open the bootstrap directly.
        Add-Content -LiteralPath "$job\Project\Config\DefaultEngine.ini" -Value @'

[/Script/EngineSettings.GameMapsSettings]
GlobalDefaultGameMode=/Script/ModArena.ArenaMode
LocalMapOptions=?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Profile=Foundry?Front=Setup
'@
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
Write-Output "Client configuration $Configuration"
Push-Location "$job\Project"
try {
    $build=Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
    & $build ModArenaEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE -UBADisableRemote "-UbaRootDir=$job\UBA" "-MaxParallelActions=$Parallel" *> "$job\EditorBuild.log"
    if($LASTEXITCODE -ne 0){ Get-Content "$job\EditorBuild.log" -Tail 15; throw "Snapshot editor build failed. See $job\EditorBuild.log" }
    # UAT only appends Windows when no parent path contains a platform name.
    # Specify the platform explicitly so nested Windows jobs have the same layout.
    $packagingFlags=@()
    if($shipping){$packagingFlags+='-nodebuginfo'}
    & $uat BuildCookRun -skipbuildeditor "-project=$project" -installed -platform=Win64 "-clientconfig=$Configuration" @packagingFlags -build -cook -stage -pak -iostore -package -archive "-archivedirectory=$job\Archive\Windows" "-map=/Engine/Maps/Entry" -unattended -noP4 -utf8output -NoCompileUAT "-ubtargs=-UbaRootDir=$job\UBA -MaxParallelActions=$Parallel -NoHotReloadFromIDE -UBADisableRemote -WaitMutex" *> $log
    if($LASTEXITCODE -ne 0){Get-Content $log -Tail 18; throw "UAT failed ($LASTEXITCODE). See $log"}
} finally {
    Pop-Location
    $env:TEMP=$oldTemp
    $env:TMP=$oldTmp
}
$binaryName=if($shipping){'ModArena-Win64-Shipping.exe'}else{'ModArena.exe'}
$binary=(Get-ChildItem "$job\Archive" -Recurse -File -Filter $binaryName | Where-Object {$_.Directory.Name -eq 'Win64'} | Select-Object -First 1)
if(!$binary){throw "Game executable missing in $job\Archive"}
$gameRoot=$binary.Directory.Parent.Parent.FullName
$mods=New-Item -ItemType Directory -Force (Join-Path $gameRoot 'Mods')
foreach($name in 'Foundry','Orbit','Surge'){
    foreach($ext in '.mod.json','.ini'){
        Copy-Item -LiteralPath "$job\Project\Mods\$name$ext" -Destination $mods.FullName
    }
}
$fort=New-Item -ItemType Directory -Force (Join-Path $mods.FullName 'Fortress')
foreach($map in 'Sunlock','Cableworks','2Fort','Well','Badlands','Dustbowl'){
    Copy-Item -LiteralPath "$job\Project\Mods\Fortress\$map.map.json" -Destination $fort.FullName
}
$windows=Split-Path -Parent $gameRoot
if(!(Test-Path -LiteralPath "$windows\ModArena.exe")){throw 'Missing Windows bootstrap executable'}
$entries=[ordered]@{
    'Play ModArena'='ArenaMode?Arena=PumpHouse?Profile=Foundry?Front=Setup'
    'Play Private'='ArenaMode?Arena=PumpHouse?Profile=Foundry?Front=Setup'
    'Play Spillway'='ArenaMode?Arena=Spillway?Profile=Orbit'
    'Play Surge'='SurgeMode?Profile=Surge'
    'Play 2Fort'='RelayMode?Arena=2Fort?Mode=CTF?Profile=Foundry'
    'Play Well'='RelayMode?Arena=Well?Mode=CTF?Profile=Foundry'
    'Play Salt Run'='SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Profile=Foundry'
    'Open Lab'='GoreLab'
}
# The standard launch is restricted to loopback. The separate LAN client
# picks its own network interface and does not offer the hosting action.
$localOptions=' -LocalSession -MULTIHOME=127.0.0.1 -port=17866'
foreach($entry in $entries.GetEnumerator()){
    if($shipping -and $entry.Key -notin 'Play ModArena','Play Private'){continue}
    $url=if($shipping){''}else{' "/Engine/Maps/Entry?game=/Script/ModArena.'+$entry.Value+'"'}
    $command='start "" "%~dp0ModArena.exe"'+$url+' -windowed -ResX=1440 -ResY=810 -NoSplash'
    if($entry.Key -eq 'Play ModArena'){$command+=$localOptions}
    if($entry.Key -eq 'Play Private'){$command+=' -PrivateClient'}
    @('@echo off',$command) | Set-Content -LiteralPath "$windows\$($entry.Key).cmd" -Encoding ascii
}
$url=if($shipping){''}else{' "/Engine/Maps/Entry?game=/Script/ModArena.'+$entries['Play ModArena']+'"'}
$launcher4K='start "" "%~dp0Archive\Windows\ModArena.exe"'+$url+' -windowed -ResX=3840 -ResY=2160 -NoSplash'
@('@echo off',($launcher4K+$localOptions)) | Set-Content -LiteralPath "$job\Play ModArena 4K.cmd" -Encoding ascii
# Keep this optional example outside the live Mods and user settings folders.
foreach($name in 'CrestDuel','GlyphDuel','TempoDuel','CadenceDuel'){
    $example="$job\Project\Mods\Fixtures\$name.profile.json"
    if($shipping -and (Test-Path -LiteralPath $example -PathType Leaf)){
        $examples=New-Item -ItemType Directory -Force "$windows\Examples"
        Copy-Item -LiteralPath $example -Destination "$($examples.FullName)\$name.json" -Force
    }
}
Get-ChildItem -LiteralPath $windows -File -Recurse | Sort-Object FullName | ForEach-Object {
    "$((Get-FileHash -LiteralPath $_.FullName).Hash) $([io.path]::GetRelativePath($job,$_.FullName))"
} | Set-Content "$job\archive-sha256.txt"
Write-Output "Packaged $($binary.FullName)"
if($shipping){
    # PackageVerify launches development-only probes. Shipping verification
    # is static, so the game never runs as part of this job.
    foreach($ext in 'pak','utoc','ucas'){
        if(!(Get-ChildItem -LiteralPath "$gameRoot\Content\Paks" -File -Filter "ModArena*.$ext" | Where-Object Length -gt 0)){
            throw "Missing Shipping $ext content"
        }
    }
    # Runtime lookups by path can silently fall back to placeholders if cooking
    # missed an entire folder. Check the staged manifest against the snapshot.
    $cooked=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach($line in Get-Content -LiteralPath "$windows\Manifest_UFSFiles_Win64.txt"){
        [void]$cooked.Add($line.Split("`t",2)[0].Replace('\','/'))
    }
    foreach($folder in 'Pickups/Roster','Rigs/Roster','Effects/Gore','Effects/VFX','Effects/Pyro','Projectiles','Pickups/Armory/Reloads','Pickups/Armory/Actions','Pickups/Armory/Atelier','Foundry/Skyline','Pickups/Salt/Props','Pickups/Relay/Crew','Pickups/Relay/Workshop'){
        $assets=@(Get-ChildItem -LiteralPath "$job\Project\Content\$folder" -Filter '*.uasset' -File -Recurse)
        if(!$assets.Count){throw "Missing Shipping source assets under $folder"}
        foreach($asset in $assets){
            $path=[IO.Path]::GetRelativePath("$job\Project",$asset.FullName).Replace('\','/')
            if(!$cooked.Contains("ModArena/$path")){throw "Missing cooked Shipping asset $path"}
        }
    }
    if(Test-Path -LiteralPath "$gameRoot\Binaries\Win64\ModArena.exe"){throw 'Found a Development executable in the Shipping job'}
    $receipt=Get-Content -LiteralPath "$job\Project\Binaries\Win64\ModArena-Win64-Shipping.target" -Raw|ConvertFrom-Json
    if($receipt.Configuration -ne 'Shipping' -or $receipt.Platform -ne 'Win64'){throw 'Shipping receipt mismatch'}
    Write-Output "Shipping SHA-256 $((Get-FileHash -LiteralPath $binary.FullName).Hash)"
}elseif($RunDevelopmentProbes){
    & "$PSScriptRoot\PackageVerify.ps1" -JobRoot $job
}else{
    Write-Output 'Development build complete. No game launched. Use PackageVerify.ps1 for explicit diagnostic runs.'
}
