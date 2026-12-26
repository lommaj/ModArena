#requires -Version 7.4
# Stage by default. A fresh verification process compares the duplicate with
# the approved skeleton and LOD. -Install promotes only new, verified assets.
[CmdletBinding()]
param(
    [string]$GameRoot=(Resolve-Path "$PSScriptRoot/../..").Path,
    [Parameter(Mandatory)][string]$EngineRoot,
    [Parameter(Mandatory)][string]$Stage,
    [switch]$UseVerified,
    [switch]$Install
)
$ErrorActionPreference='Stop'
$stage=[IO.Path]::GetFullPath($Stage).TrimEnd([char]92)
$live=[IO.Path]::GetFullPath("$GameRoot/Content/Rigs/Grip")
function Assert-GlovePath([string]$Path){
    $path=[IO.Path]::GetFullPath($Path)
    $parent=[IO.Path]::GetDirectoryName($path)
    if($parent){Assert-GlovePath $parent}
    try{$attrs=[IO.File]::GetAttributes($path)}
    catch [IO.FileNotFoundException],[IO.DirectoryNotFoundException]{return}
    if($attrs -band [IO.FileAttributes]::ReparsePoint){throw "Linked path $path"}
}
function Get-GloveHashes([string]$Folder,[string[]]$Files){
    $out=[ordered]@{}
    foreach($name in $Files){
        $file="$Folder/$name"
        Assert-GlovePath $file
        $out[$name]=(Get-FileHash -Algorithm SHA256 -LiteralPath $file).Hash
    }
    return $out
}
function Test-GloveHashes([string]$Folder,[string[]]$Files,$Expected){
    $actual=Get-GloveHashes $Folder $Files
    if($actual.Count -ne $Expected.Count){throw "File count mismatch in $Folder"}
    foreach($name in $Files){
        if($actual[$name] -cne $Expected[$name]){throw "Hash changed: $Folder/$name"}
    }
}
Assert-GlovePath $stage
Assert-GlovePath $live
if(!(Test-Path -LiteralPath "$GameRoot/ModArena.uproject") -or
    $stage -eq [IO.Path]::GetFullPath($GameRoot) -or $stage.StartsWith([IO.Path]::GetFullPath($GameRoot)+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Require a separate staging path and valid game project.'}
$slots='Binding','Ceramic','Rubber','Signal','Leather','Woven','Titanium'
$deps=@('SK_Glove_L.uasset','SK_Glove_L_Skeleton.uasset')+@($slots|ForEach-Object{"M_Grip_$_.uasset"})
$packages=@('SK_Glove_L158.uasset','T_Tactical158_Twill.uasset','M_Tactical158_Cloth.uasset')+@($slots|ForEach-Object{"MI_Tactical158_$_.uasset"})
$scripts='StageGlove.ps1','StageGlove.py'
$receipt="$stage/Receipt.json"
Assert-GlovePath $receipt
if($UseVerified){
    $data=Get-Content -LiteralPath $receipt -Raw|ConvertFrom-Json -AsHashtable
    if($data.id -cne 'SK_Glove_L158' -or $data.folder -cnotmatch '^Ready-[0-9a-f]{32}\z'){throw 'Invalid receipt'}
} else {
    $data=[ordered]@{
        id='SK_Glove_L158'
        folder="Ready-$([guid]::NewGuid().ToString('N'))"
        scripts=Get-GloveHashes $PSScriptRoot $scripts
        source=Get-GloveHashes $live $deps
    }
}
if($data.source['SK_Glove_L.uasset'] -cne 'CC9EF4C9DF13E391B5F489A46E8D5D7C41377FC66DE72EF83B180375D028D66D'){throw 'Unreviewed source mesh'}
$ready="$stage/$($data.folder)"
$copy="$ready/Content/Rigs/Grip"
$duplicate="$copy/Tactical158"
Assert-GlovePath $duplicate
if(!$UseVerified){
    $null=New-Item -ItemType Directory -Path $ready
    $null=[IO.Directory]::CreateDirectory($copy)
    foreach($name in $deps){Copy-Item -LiteralPath "$live/$name" -Destination "$copy/$name"}
    $project="$ready/Glove.uproject"
    Set-Content -LiteralPath $project -Value '{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true}]}' -Encoding utf8
    $env:MA_GLOVE_STAGE=$stage
    $env:MA_GLOVE_ROOT=$data.folder
    foreach($pass in 'Import','Verify'){
        $env:MA_GLOVE_PASS=$pass
        Write-Host "$pass SK_Glove_L158 in $ready"
        & "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $project -run=pythonscript "-script=$PSScriptRoot/StageGlove.py" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ABSLOG=$ready/$pass.log" *> $null
        if($LASTEXITCODE -or !(Select-String -LiteralPath "$ready/$pass.log" -SimpleMatch -Quiet 'SUPPORT_GLOVE PASS')){throw "Check $ready/$pass.log"}
        if($pass -eq 'Import'){
            $data.packages=Get-GloveHashes $duplicate $packages
            $data.report=(Get-FileHash -LiteralPath "$ready/Import.json").Hash
        }
    }
}
Test-GloveHashes $PSScriptRoot $scripts $data.scripts
Test-GloveHashes $live $deps $data.source
Test-GloveHashes $copy $deps $data.source
Test-GloveHashes $duplicate $packages $data.packages
foreach($name in 'Import.json','Verify.json'){
    Assert-GlovePath "$ready/$name"
    if((Get-FileHash -LiteralPath "$ready/$name").Hash -cne $data.report){throw 'Fresh load disagrees with import'}
}
$info=Get-Content -LiteralPath "$ready/Verify.json" -Raw|ConvertFrom-Json -AsHashtable
if($info.id -cne 'SK_Glove_L158' -or $info.vertices -lt 11912 -or $info.sections -lt 7 -or $info.tangent_sections -ne $info.sections){throw 'Incomplete mesh audit'}
$actual=@(Get-ChildItem -LiteralPath "$ready/Content" -Recurse -File -Filter '*.uasset')
if($actual.Count -ne ($deps.Count + $packages.Count)){throw 'Unexpected packages in scratch project'}
if(!$UseVerified){$data | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath $receipt -Encoding utf8}
Write-Host "Verified $($info.vertices) LOD0 vertices, $($info.sections) tangent sections; receipt $receipt"
if($Install){
    $dest="$live/Tactical158"
    Assert-GlovePath $dest
    if(Test-Path -LiteralPath $dest){
        Test-GloveHashes $dest $packages $data.packages
        Write-Host 'Identical packages already installed.'
        return
    }
    # Create the complete directory at a fresh local sibling path before the
    # atomic rename. No writes over a previous package, even on retry.
    $tmp="$live/.Glove-$([guid]::NewGuid().ToString('N'))"
    Assert-GlovePath $tmp
    $null=New-Item -ItemType Directory -Path $tmp
    try{
        foreach($name in $packages){[IO.File]::Copy("$duplicate/$name","$tmp/$name",$false)}
        Test-GloveHashes $tmp $packages $data.packages
        [IO.Directory]::Move($tmp,$dest)
    } finally {
        if(Test-Path -LiteralPath $tmp){
            Assert-GlovePath $tmp
            foreach($name in $packages){
                if(Test-Path -LiteralPath "$tmp/$name"){Remove-Item -LiteralPath "$tmp/$name"}
            }
            [IO.Directory]::Delete($tmp,$false)
        }
    }
    Test-GloveHashes $dest $packages $data.packages
    Test-GloveHashes $live $deps $data.source
    Write-Host "Installed $($packages.Count) new assets under $dest"
}