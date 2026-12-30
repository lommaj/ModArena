#requires -Version 7.4
# Stage by default. After review, run with -UseVerified -Install to promote the eight hardware and surface packages.
[CmdletBinding()]
param(
    [string]$Stage='C:/MA-Work/Art158',
    [string]$EngineRoot="$HOME/Epic Games/UE_5.9",
    [switch]$UseVerified,
    [switch]$Install
)
$ErrorActionPreference='Stop'
$root=(Get-Item "$PSScriptRoot/../../..").FullName
$Stage=(Get-Item -LiteralPath $Stage).FullName
if($Stage -eq $root -or $Stage.StartsWith("$root\", [StringComparison]::OrdinalIgnoreCase)){
    throw 'Stage outside the game project.'
}
$receipt="$Stage/sleeve_verified.json"
$armory='Pickups/Armory'
$atelier="$armory/Atelier"
$surfaces="$atelier/Sleeve158"
$maps='BaseColor','ORM','Normal','Emissive'
$inputs=@(
    'fbx/SM_LanceSleeve.fbx'
    'fbx/SM_LanceSleeve_Action.fbx'
    'fbx/SM_LanceSleeve_Arm.fbx'
    foreach($map in $maps){"textures/$map.png"}
)
# M_AF_HeroPBR uses the Hero157 BFG10K textures for its default parameter values.
$dependencies=@(
    "$atelier/M_AF_HeroPBR.uasset"
    "$atelier/M_AF_Light.uasset"
    foreach($map in $maps){"$atelier/Hero157/T_BFG10K_$map.uasset"}
)
$packages=@(
    "$armory/SM_LanceSleeve.uasset"
    "$armory/Actions/SM_LanceSleeve_Action.uasset"
    "$armory/Actions/SM_LanceSleeve_Arm.uasset"
    "$surfaces/MI_AF_Hero_LanceSleeve.uasset"
    "$surfaces/MI_AF_LanceSleeve_Arm.uasset"
    "$surfaces/MI_AF_LanceSleeve_Ion.uasset"
    foreach($map in $maps){"$surfaces/T_LanceSleeve_$map.uasset"}
)

function Get-SleeveHashes([string]$Directory,[string[]]$Paths){
    $hashes=[ordered]@{}
    foreach($rel in $Paths){
        $file=Get-Item -LiteralPath "$Directory/$rel"
        if($file.Length -le 0){throw "Empty file $file"}
        $hashes[$rel]=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    }
    return $hashes
}
function Test-SleeveHashes([string]$Directory,[string[]]$Paths,$Expected){
    if($Expected.Count -ne $Paths.Count){throw "Stale or incomplete sleeve receipt for $Directory. Restage before install."}
    $actual=Get-SleeveHashes $Directory $Paths
    foreach($rel in $Paths){
        if($actual[$rel] -ne $Expected[$rel]){throw "SHA256 mismatch for $Directory/$rel"}
    }
}

if($UseVerified){
    $data=Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json -AsHashtable
    if($data.ready -cnotmatch '^Ready(-[0-9a-f]{32})?$'){throw "Invalid staging folder in $receipt"}
    $ready="$Stage/$($data.ready)"
}else{
    # Retry in a fresh project. Never reuse a stale asset, report or prior failed import.
    $folder=if(Test-Path -LiteralPath "$Stage/Ready"){"Ready-$([guid]::NewGuid().ToString('N'))"}else{'Ready'}
    $ready="$Stage/$folder"
    $data=[ordered]@{
        ready=$folder
        inputs=Get-SleeveHashes $Stage $inputs
        dependencies=Get-SleeveHashes "$root/Content" $dependencies
    }
    $null=New-Item -ItemType Directory -Path $ready
    foreach($rel in $dependencies){
        $target="$ready/Content/$rel"
        $null=[IO.Directory]::CreateDirectory((Split-Path -Parent $target))
        Copy-Item -LiteralPath "$root/Content/$rel" -Destination $target
    }
    $project="$ready/Armory.uproject"
    Set-Content -LiteralPath $project -Value '{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true}]}' -Encoding utf8
    $env:MA_SLEEVE_STAGE=$Stage
    $env:MA_SLEEVE_READY=$folder
    foreach($pass in 'Import','Verify'){
        $env:MA_VERIFY=if($pass -eq 'Verify'){'1'}else{'0'}
        Write-Host "$pass sleeve in $ready"
        & "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $project -run=pythonscript "-script=$PSScriptRoot/ImportSleeve158.py" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ExecCmds=Interchange.FeatureFlags.Import.FBX 0" "-ABSLOG=$ready/$pass.log" *> $null
        if($LASTEXITCODE){throw "Check $ready/$pass.log"}
        if($pass -eq 'Import'){
            $data.packages=Get-SleeveHashes "$ready/Content" $packages
            $data.report=(Get-FileHash -LiteralPath "$ready/sleeve_staged.json").Hash
        }
    }
}

Test-SleeveHashes $Stage $inputs $data.inputs
Test-SleeveHashes "$root/Content" $dependencies $data.dependencies
Test-SleeveHashes "$ready/Content" $dependencies $data.dependencies
Test-SleeveHashes "$ready/Content" $packages $data.packages
foreach($report in 'sleeve_staged.json','sleeve_checked.json'){
    if((Get-FileHash -LiteralPath "$ready/$report").Hash -ne $data.report){throw "Sleeve reload mismatch in $report"}
}
$results=Get-Content -LiteralPath "$ready/sleeve_checked.json" -Raw | ConvertFrom-Json -AsHashtable
if($results.meshes.Count -ne 3 -or $results.lod0_triangles -le 0){throw 'Incomplete mesh audit'}
if($results.arm_material -cne 'MI_AF_LanceSleeve_Arm' -or $results.arm_emission -ne 0){
    throw 'Missing or emissive sleeve arm material'
}
if(!$UseVerified){$data | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $receipt -Encoding utf8}
Write-Host "Verified $($packages.Count) packages and $($results.lod0_triangles) LOD0 triangles. See $ready/sleeve_checked.json"
if(!$Install){return}

# The studio arm and its non-emissive material are fit references only.
# First-person arms are extracted from the roster and installed separately.
$packages=@($packages | Where-Object { $_ -cnotmatch 'LanceSleeve_Arm\.uasset$' })
if($packages.Count -ne 8){throw 'Expected eight hardware and surface packages'}
$installedHashes=[ordered]@{}
foreach($rel in $packages){$installedHashes[$rel]=$data.packages[$rel]}

$csv="$root/Docs/Art/Armory.csv"
$rows=@{}
foreach($row in Import-Csv -LiteralPath $csv){$rows.Add($row.Package,$row)}
$license='Project-owned Blender LanceSleeve158 and baked PBR surfaces'
$backup="$ready/Before"
$null=[IO.Directory]::CreateDirectory($backup)
if(!(Test-Path -LiteralPath "$backup/Armory.csv")){Copy-Item -LiteralPath $csv -Destination "$backup/Armory.csv"}
foreach($rel in $packages){
    $target="$root/Content/$rel"
    if($rows.ContainsKey($rel) -and ($rows[$rel].Source -cne 'Armory' -or $rows[$rel].License -cne $license)){
        throw "Refusing to replace an unrelated inventory row: $rel"
    }
    if(Test-Path -LiteralPath $target){
        $current=(Get-FileHash -LiteralPath $target).Hash
        if($current -eq $data.packages[$rel]){continue}
        if(!$rows.ContainsKey($rel) -or $rows[$rel].SHA256 -ne $current){
            throw "Refusing to overwrite unrelated or locally changed asset: $rel"
        }
        $null=[IO.Directory]::CreateDirectory((Split-Path -Parent "$backup/$rel"))
        if(!(Test-Path -LiteralPath "$backup/$rel")){Copy-Item -LiteralPath $target -Destination "$backup/$rel"}
    }
}
foreach($rel in $packages){
    $target="$root/Content/$rel"
    $null=[IO.Directory]::CreateDirectory((Split-Path -Parent $target))
    Copy-Item -LiteralPath "$ready/Content/$rel" -Destination $target
    $rows[$rel]=[pscustomobject]@{Source='Armory'; Package=$rel; SHA256=$data.packages[$rel]; License=$license}
}
Test-SleeveHashes "$root/Content" $packages $installedHashes
# Retain the 10-package Blender reference receipt and a distinct runtime receipt.
$data.packages=$installedHashes
$data | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$Stage/sleeve_installed.json" -Encoding utf8
$rows.Values | Sort-Object Package | Export-Csv -LiteralPath $csv -UseQuotes AsNeeded -Encoding utf8
Write-Host "Installed $($packages.Count) sleeve packages and updated Docs/Art/Armory.csv."
