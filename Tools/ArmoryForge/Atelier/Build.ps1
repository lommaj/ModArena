#requires -Version 7.4
# Run with a fresh scratch directory. Only -Install writes project content.
[CmdletBinding()]
param(
    [string]$Work="C:\MA-Work\Armory-$(Get-Date -Format yyyyMMdd-HHmmss)-$PID",
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$Blender='blender-launcher.exe',
    [switch]$Install,
    [switch]$UseVerified
)
$ErrorActionPreference='Stop'
$root=(Get-Item "$PSScriptRoot/../../..").FullName
$Work=[IO.Path]::GetFullPath($Work)
$env:MA_ATELIER=$Work
$proj="$Work/Ready/Armory.uproject"
if(!$UseVerified){
    if(Test-Path -LiteralPath $proj){throw 'Choose an empty staging directory.'}
    [IO.Directory]::CreateDirectory("$Work/Ready/Content")|Out-Null
    [IO.File]::WriteAllText($proj,'{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true}]}')
    $env:MA_ONLY=''
    foreach($script in 'Surfaces','BuildArsenal','Library'){
        & $Blender -b --factory-startup --python-exit-code 1 --python "$PSScriptRoot/$script.py"
        if($LASTEXITCODE){throw "Blender failed while running $script"}
    }
    foreach($pass in 'Import','Verify'){
        $env:MA_VERIFY=if($pass -eq 'Verify'){'1'}else{'0'}
        & "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $proj -run=pythonscript "-script=$PSScriptRoot/ImportArsenal.py" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ExecCmds=Interchange.FeatureFlags.Import.FBX 0" "-ABSLOG=$Work/$pass.log" *> $null
        if($LASTEXITCODE){throw "Check $Work/$pass.log"}
    }
}
$results=Get-Content "$Work/verified.json" -Raw|ConvertFrom-Json
if($results.Count -ne 112 -or (Get-FileHash "$Work/imported.json").Hash -ne (Get-FileHash "$Work/verified.json").Hash){
    throw 'The fresh-load audit does not match the import.'
}
$src=Get-Item "$Work/Ready/Content/Pickups/Armory"
$assets=Get-ChildItem $src.FullName -Recurse -Filter '*.uasset' -File
if($assets.Count -ne 229){throw "Unexpected package count $($assets.Count)"}
if(!$Install){Write-Host "Verified $($assets.Count) packages in $Work";return}
$csv="$root/Docs/Art/Armory.csv"
$rows=@{}
foreach($row in (Import-Csv $csv)){$rows[$row.Package]=$row}
foreach($item in $assets){
    $rel=[IO.Path]::GetRelativePath($src.FullName,$item.FullName).Replace('\','/')
    if($rel -notmatch '^((Reloads/|Actions/)?SM_\w+|Atelier/(M|MI|T)_AF_\w+)\.uasset$'){throw $rel}
    $pkg="Pickups/Armory/$rel"
    $target="$root/Content/$pkg"
    if(Test-Path -LiteralPath $target){
        $backup="$Work/Before/$pkg"
        [IO.Directory]::CreateDirectory((Split-Path $backup))|Out-Null
        if(!(Test-Path -LiteralPath $backup)){Copy-Item -LiteralPath $target -Destination $backup}
    }
    [IO.Directory]::CreateDirectory((Split-Path $target))|Out-Null
    Copy-Item -LiteralPath $item.FullName -Destination $target
    $hash=(Get-FileHash $target).Hash
    if($hash -ne (Get-FileHash $item.FullName).Hash){throw $pkg}
    $rows[$pkg]=[pscustomobject]@{Source='Armory';Package=$pkg;SHA256=$hash;License='Project-owned Blender 5.3 mechanical arsenal and PBR surfaces'}
}
$header=Get-Content $csv -First 2
$entries=$rows.Values|Sort-Object Package|ForEach-Object {"$($_.Source),$($_.Package),$($_.SHA256),$($_.License)"}
[IO.File]::WriteAllLines($csv,($header+$entries))
Copy-Item "$Work/ArmoryProfiles.inl" "$root/Source/ModArena/ArmoryProfiles.inl"
Write-Host "Installed $($assets.Count) verified packages and matching motion profiles."

