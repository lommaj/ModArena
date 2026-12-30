#requires -Version 7.4
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Install','Snapshot','RefreshWarmup','Build','Cook','Stage','Verify')][string]$Step,
    [string]$Job='C:\MA-Work\Linux59',
    [string]$Snapshot='Match',
    [ValidatePattern('^Archive[A-Za-z0-9_-]{0,22}$')][string]$ArchiveName='Archive',
    [switch]$ReuseWarmup,
    [string]$SourceEngine='C:\MA-Work\UE59',
    [string]$EditorEngine="$HOME\Epic Games\UE_5.9",
    [ValidateRange(1,24)][int]$Parallel=5
)
$ErrorActionPreference='Stop'
if($Snapshot -cnotmatch '^[A-Za-z0-9_-]{1,22}$'){throw 'Use a short snapshot name without path separators.'}
$root=Split-Path $PSScriptRoot -Parent
$Job=[IO.Path]::GetFullPath($Job)
$project=Join-Path $Job $Snapshot
$cook=Join-Path $Job "Cook-$Snapshot"
$archive=Join-Path $Job $ArchiveName
if($archive -eq $project){throw 'The archive and source snapshot must have distinct names.'}
$stage=Join-Path $archive 'LinuxServer'
$sdk=Join-Path $Job 'SDK'
$v='v26_clang-20.1.8-rockylinux8'
$version=Get-Content "$SourceEngine\Engine\Config\Linux\Linux_SDK.json" -Raw | ConvertFrom-Json
if($version.MainVersion -ne $v){throw "Expected engine Linux SDK $v. Found $($version.MainVersion)"}
$stamp=Get-Date -Format 'yyyyMMdd-HHmmss'
$parts='Config','Content','Mods','Source','ModArena.uproject'
$compiler="$sdk\x86_64-unknown-linux-gnu\bin\clang++.exe"
function Test-ModArenaSDK {
    if(!(Test-Path $compiler) -or (Get-Content "$sdk\ToolchainVersion.txt" -Raw).Trim() -ne $v){throw 'Run Install to prepare the Epic Linux SDK.'}
    $details=& $compiler --version
    if($LASTEXITCODE -or $details[0] -notmatch 'clang version 20\.1\.8'){throw 'Cross toolchain version check failed.'}
}
function Get-ModArenaDigest([string]$Folder){
    foreach($part in $parts){
        Get-ChildItem -LiteralPath "$Folder\$part" -File -Recurse | Sort-Object FullName | Get-FileHash |
            ForEach-Object {"$($_.Hash) $([IO.Path]::GetRelativePath($Folder,$_.Path))"}
    }
}
function Test-ModArenaSnapshot {
    if(!(Test-Path "$project\Source\ModArenaServer.Target.cs") -or !(Test-Path "$project\inputs.txt")){ throw 'Run Snapshot first.' }
    if(Compare-Object (Get-Content "$project\inputs.txt") (Get-ModArenaDigest $project)){throw 'The snapshot changed. Start a new snapshot to keep the target and cook in sync.'}
}
function Copy-ModArenaInputs([string]$From,[string]$To){
    New-Item -ItemType Directory -Path $To | Out-Null
    foreach($part in $parts){Copy-Item -LiteralPath "$From\$part" -Destination $To -Recurse}
}
function Assert-LinuxStage {
    $game="$stage\ModArena"
    $binary="$game\Binaries\Linux\ModArenaServer"
    $elf=Get-Content -LiteralPath $binary -AsByteStream -TotalCount 20
    if([Convert]::ToHexString($elf[0..5]) -ne '7F454C460201' -or $elf[18] -ne 62 -or $elf[19] -ne 0){throw "Expected little-endian 64-bit x86 Linux ELF at $binary"}
    if(!(Test-Path "$stage\Engine\Content\Maps\Entry.umap")){throw 'Cooked entry map absent.'}
    if(!(Test-Path "$game\Content\Rigs\Rook\SK_Rook.uasset")){throw 'Cooked Rook opponent mesh absent.'}
    # Use the archived input list so each generation checks every one of
    # its own pickup meshes and materials, including any shared finishes.
    $pickups="$project\Content\Pickups"
    if(Test-Path -LiteralPath $pickups -PathType Container){
        foreach($source in Get-ChildItem -LiteralPath $pickups -Recurse -File -Filter '*.uasset'){
            $asset=[IO.Path]::GetRelativePath($project,$source.FullName)
            if(!(Test-Path -LiteralPath "$game\$asset" -PathType Leaf)){
                throw "Missing cooked pickup asset $asset"
            }
        }
    }
    foreach($f in $files){
        if((Get-FileHash "$game\Mods\$f").Hash -ne (Get-FileHash "$project\Mods\$f").Hash){throw "Profile or layout mismatch at $f"}
    }
    # Report which native libraries must be provided by the runtime image.
    # readelf examines the copied files without running the staged server.
    $readelf="$sdk\x86_64-unknown-linux-gnu\bin\x86_64-unknown-linux-gnu-readelf.exe"
    if(Test-Path $readelf){
        $native=@(Get-ChildItem -LiteralPath $stage -File -Recurse | Where-Object {$_.Name -match '\.so(\.[0-9]+)*$' -or $_.FullName -eq $binary})
        $report=foreach($elfFile in $native){
            # Epic ships an ld INPUT directive at the unversioned MsQuic
            # filename. Validate its target, then inspect the actual library.
            if($elfFile.Name -ceq 'libmsquic.so' -and $elfFile.Length -lt 64 -and
               (Get-Content -LiteralPath $elfFile.FullName -Raw).Trim() -ceq 'INPUT (libmsquic.so.2)'){
                if(!(Test-Path -LiteralPath ($elfFile.FullName+'.2') -PathType Leaf)){throw 'Missing MsQuic runtime.'}
                continue
            }
            $details=& $readelf -d -V $elfFile.FullName
            if($LASTEXITCODE){throw "Cannot inspect $($elfFile.Name)"}
            $libs=foreach($line in $details){
                if($line -match 'NEEDED.*\[(.+)\]'){$Matches[1]}
            }
            $versions=foreach($line in $details){
                if($line -match 'Name: GLIBC_(\d+\.\d+(\.\d+)?)\s'){[Version]$Matches[1]}
            }
            [pscustomobject]@{
                File=[IO.Path]::GetRelativePath($stage,$elfFile.FullName).Replace('\','/')
                HostDependencies=@($libs | Where-Object {$_ -cnotin $native.Name})
                HighestGLIBC=[string]($versions | Sort-Object -Descending | Select-Object -First 1)
            }
        }
        $report | ConvertTo-Json -Depth 5 -AsArray | Set-Content "$archive\LinuxDependencies.json"
        Write-Output "Linux libraries and direct version requirements in $archive\LinuxDependencies.json"
    }
    Write-Output "Verified Linux x86_64 stage $stage"
    Write-Output "Executable $binary"
    Get-FileHash $binary
}
$files=@('Foundry.ini','Foundry.mod.json','Orbit.ini','Orbit.mod.json','Surge.ini','Surge.mod.json','Fortress\Cableworks.map.json','Fortress\Sunlock.map.json','Fortress\2Fort.map.json','Fortress\Well.map.json','Fortress\Badlands.map.json','Fortress\Dustbowl.map.json')
if($Step -eq 'Install'){
    if(Test-Path $compiler){Test-ModArenaSDK;Write-Output "Verified installed SDK at $sdk";return}
    New-Item -ItemType Directory -Path "$Job\Tools" -Force | Out-Null
    $exe="$Job\Tools\$v.exe"
    if(!(Test-Path -LiteralPath $exe)){
        curl.exe -fsSL --retry 2 "https://cdn.unrealengine.com/CrossToolchain_Linux/$v.exe" -o $exe
        if($LASTEXITCODE){throw 'SDK download failed.'}
    }
    $sig=Get-AuthenticodeSignature -LiteralPath $exe
    if($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notmatch 'CN=Epic Games Inc\.'){throw 'Expected a valid Epic Games signature.'}
    if((Get-FileHash $exe).Hash -ne '02DEE9F48CC65C5ABBC9CC429271115F1CCE68EBCEF632DB42BA4B5C9DBE2088'){throw 'SDK hash mismatch. Review the upstream release.'}
    & "$env:ProgramFiles\7-Zip\7z.exe" x $exe "-o$sdk" 'x86_64-unknown-linux-gnu\*' ToolchainVersion.txt -y *> "$Job\Extract.log"
    if($LASTEXITCODE){throw 'See Extract.log for the 7-Zip error.'}
    Test-ModArenaSDK
    Write-Output "Installed x86_64 toolchain at $sdk"
    return
}
if($Step -eq 'Snapshot'){
    & "$PSScriptRoot\LargeArt.ps1"
    Copy-ModArenaInputs $root $project
    Get-ModArenaDigest $project | Set-Content "$project\inputs.txt"
    if(Compare-Object (Get-Content "$project\inputs.txt") (Get-ModArenaDigest $root)){throw 'Inputs changed during snapshot. Choose a fresh snapshot name.'}
    Write-Output "Snapshot ready at $project"
    return
}
Test-ModArenaSnapshot
if($Step -in @('Stage','Verify') -and (Test-Path -LiteralPath "$project\Mods\Equipment" -PathType Container)){
    # Only data catalogs are additional runtime files. Do not ship fixtures,
    # creator examples, machine-specific host plans or user data.
    foreach($catalog in Get-ChildItem -LiteralPath "$project\Mods\Equipment" -File -Filter '*.json' -Recurse){
        $files+=[IO.Path]::GetRelativePath("$project\Mods",$catalog.FullName)
    }
}
if($ReuseWarmup -or $Step -eq 'RefreshWarmup'){
    # The Linux target puts ALL engine objects under the project's Intermediate
    # tree. Preserve its path and absolute includes when refreshing a local job.
    $frozen=$project
    $project=Join-Path $Job 'Project'
    if($project -eq $frozen){throw 'Use a separate snapshot name for the new frozen inputs.'}
    Test-ModArenaSnapshot
    if($Step -eq 'RefreshWarmup'){
        if(!(Test-Path "$project\Intermediate\Build\Linux\x64\ModArenaServer")){throw 'Expected a prior Linux compile under Project.'}
        $old=@{}
        foreach($row in Get-Content "$project\inputs.txt"){$old[$row.Substring(65)]=$row.Substring(0,64)}
        $new=@{}
        foreach($row in Get-Content "$frozen\inputs.txt"){$new[$row.Substring(65)]=$row.Substring(0,64)}
        foreach($path in $old.Keys){if(!$new.ContainsKey($path)){throw "Extra input $path in the old snapshot. Use a fresh build."}}
        $prior=Join-Path $Job "Prior-$stamp"
        Copy-ModArenaInputs $project $prior
        Copy-Item "$project\inputs.txt" $prior
        $count=0
        foreach($path in $new.Keys){
            if($new[$path] -eq $old[$path]){continue}
            $target=Join-Path $project $path
            New-Item -ItemType Directory -Path (Split-Path $target -Parent) -Force | Out-Null
            Copy-Item -LiteralPath "$frozen\$path" -Destination $target -Force
            ++$count
        }
        Copy-Item "$frozen\inputs.txt" "$project\inputs.txt" -Force
        Test-ModArenaSnapshot
        Write-Output "Updated $count project files. Previous inputs preserved under $prior"
        return
    }
    if((Get-FileHash "$project\inputs.txt").Hash -ne (Get-FileHash "$frozen\inputs.txt").Hash){throw 'RefreshWarmup first after the earlier build exits.'}
}
if($Step -eq 'Verify'){
    if((Get-FileHash "$archive\stage-complete.txt").Hash -ne (Get-FileHash "$project\inputs.txt").Hash){throw 'Archive and source are from different snapshots.'}
    Assert-LinuxStage
    return
}
Test-ModArenaSDK
$vars=@{TMP=$env:TMP;TEMP=$env:TEMP;LINUX_MULTIARCH_ROOT=$env:LINUX_MULTIARCH_ROOT}
try {
    $env:LINUX_MULTIARCH_ROOT=$sdk
    $env:TMP="$Job\Temp"
    $env:TEMP=$env:TMP
    New-Item -ItemType Directory -Path $env:TMP -Force | Out-Null
    if($Step -eq 'Build'){
        $log="$Job\Server-$stamp.log"
        Write-Output "Build log $log"
        & "$SourceEngine\Engine\Build\BatchFiles\Build.bat" ModArenaServer Linux Development "-Project=$project\ModArena.uproject" -WaitMutex -NoHotReloadFromIDE -UBADisableRemote "-MaxParallelActions=$Parallel" "-UbaRootDir=$Job\UBA" *> $log
        if($LASTEXITCODE -or !(Test-Path "$project\Binaries\Linux\ModArenaServer")){Get-Content $log -Tail 20;throw "Linux build failed. See $log"}
        Write-Output "Built $project\Binaries\Linux\ModArenaServer"
        return
    }
    if($Step -eq 'Cook'){
        if(!(Test-Path "$cook\Project")){
            Copy-ModArenaInputs $project "$cook\Project"
            if(Compare-Object (Get-Content "$project\inputs.txt") (Get-ModArenaDigest "$cook\Project")){throw 'Cook inputs differ.'}
            Add-Content "$cook\Project\Config\DefaultGame.ini" -Value @"

[/Script/UnrealEd.ProjectPackagingSettings]
+DirectoriesToAlwaysCook=(Path="/Game/Environment/Common")
+DirectoriesToAlwaysCook=(Path="/Game/Characters/Mannequins/Anims/Unarmed")
+DirectoriesToAlwaysCook=(Path="/Game/Rigs")
+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")
+DirectoriesToAlwaysCook=(Path="/Engine/EngineSky/VolumetricClouds")
+DirectoriesToAlwaysCook=(Path="/Engine/EngineDebugMaterials")
"@
            Get-ModArenaDigest "$cook\Project" | Set-Content "$cook\cook-inputs.txt"
            Copy-Item "$project\inputs.txt" -Destination "$cook\inputs.txt"
        }
        if((Get-FileHash "$project\inputs.txt").Hash -ne (Get-FileHash "$cook\inputs.txt").Hash -or
            (Compare-Object (Get-Content "$cook\cook-inputs.txt") (Get-ModArenaDigest "$cook\Project"))){throw 'Stale cook copy.'}
        $uproject="$cook\Project\ModArena.uproject"
        Write-Output "Editor log $cook\Editor-$stamp.log"
        & "$EditorEngine\Engine\Build\BatchFiles\Build.bat" ModArenaEditor Win64 Development "-Project=$uproject" "-MaxParallelActions=$Parallel" -UBADisableRemote -WaitMutex -NoHotReloadFromIDE "-UbaRootDir=$cook\UBA" *> "$cook\Editor-$stamp.log"
        if($LASTEXITCODE){
            Select-String -LiteralPath "$cook\Editor-$stamp.log" -Pattern 'error[: ]' | Select-Object -First 12 | ForEach-Object {$_.Line}
            throw "Cook editor build failed. See $cook\Editor-$stamp.log"
        }
        $log="$cook\Cook-$stamp.log"
        Write-Output "Cook log $log"
        $p=Start-Process -FilePath "$EditorEngine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList @("`"$uproject`"",'-run=Cook','-MULTIHOME=127.0.0.1','-NoMessaging','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False','-SkipZenStore','-TargetPlatform=LinuxServer','-Map=/Engine/Maps/Entry','-unattended','-nop4','-nosound','-nullrhi','-NoLiveCoding','-NoSplash',"-AbsLog=`"$log`"") -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$cook\Cook-$stamp.out" -RedirectStandardError "$cook\Cook-$stamp.err"
        if($p.ExitCode -or !(Test-Path "$cook\Project\Saved\Cooked\LinuxServer\Engine\Content\Maps\Entry.umap")){throw "LinuxServer cook failed. See $log"}
        Write-Output "Cooked LinuxServer from $uproject"
        return
    }
    if($Step -eq 'Stage'){
        if((Get-FileHash "$project\inputs.txt").Hash -ne (Get-FileHash "$cook\inputs.txt").Hash){throw 'Server and cook mismatch.'}
        if(!(Test-Path "$project\Binaries\Linux\ModArenaServer")){throw 'Build server first.'}
        if(Test-Path "$archive\stage-complete.txt"){throw 'Choose a fresh job to preserve the completed archive.'}
        $from="$cook\Project\Saved\Cooked\LinuxServer"
        if(!(Test-Path "$from\Engine\Content\Maps\Entry.umap")){throw 'Cook the server map first.'}
        $to="$project\Saved\Cooked"
        New-Item -ItemType Directory -Path $to -Force | Out-Null
        Copy-Item -LiteralPath $from -Destination $to -Recurse -Force
        New-Item -ItemType Directory -Path $archive -Force | Out-Null
        $log="$Job\Stage-$stamp.log"
        Write-Output "Stage log $log"
        # A server-only Linux archive is rooted at the supplied directory.
        & "$SourceEngine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$project\ModArena.uproject" -server -noclient -serverplatform=Linux -serverconfig=Development -skipbuild -skipbuildeditor -skipcook -skipiostore -stage -nodebuginfo -archive "-archivedirectory=$stage" -unattended -nop4 -utf8output *> $log
        if($LASTEXITCODE){Get-Content $log -Tail 18;throw "Stage failed. See $log"}
        $mods="$stage\ModArena\Mods"
        New-Item -ItemType Directory -Path "$mods\Fortress" -Force | Out-Null
        foreach($f in $files){
            New-Item -ItemType Directory -Path (Split-Path -Parent "$mods\$f") -Force | Out-Null
            Copy-Item -LiteralPath "$project\Mods\$f" -Destination "$mods\$f"
        }
        Assert-LinuxStage
        Copy-Item "$project\inputs.txt" -Destination "$archive\stage-complete.txt"
    }
}finally{
    foreach($name in $vars.Keys){[Environment]::SetEnvironmentVariable($name,$vars[$name],'Process')}
}
