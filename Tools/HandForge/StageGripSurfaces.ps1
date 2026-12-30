#requires -Version 7.4
# Generate detail maps in memory, stage in a new scratch project, then
# verify the same assets after reload. Installation is always explicit.
[CmdletBinding()]
param(
    [Parameter(Mandatory,ParameterSetName='Build')][string]$EngineRoot,
    [Parameter(Mandatory,ParameterSetName='Check')][switch]$CheckTiles,
    [Parameter(Mandatory,ParameterSetName='Install')][switch]$Install,
    [Parameter(ParameterSetName='Build')][Parameter(ParameterSetName='Install')]
    [string]$Stage='C:\MA-Work\Art158GripSurfaces'
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$game=[IO.Path]::GetFullPath("$PSScriptRoot/../..")
$live="$game/Content/Rigs/Grip"
$art="$game/Tools/ArmoryForge/Atelier/Surfaces"

function Assert-GripPath([string]$Path) {
    $path=[IO.Path]::GetFullPath($Path)
    $parent=[IO.Path]::GetDirectoryName($path)
    if($parent){Assert-GripPath $parent}
    try{$attrs=[IO.File]::GetAttributes($path)}
    catch [IO.FileNotFoundException],[IO.DirectoryNotFoundException]{return}
    if($attrs -band [IO.FileAttributes]::ReparsePoint){throw "Linked path $path"}
}
function Get-GripHashes([string]$Folder,[string[]]$Files){
    $result=[ordered]@{}
    foreach($file in $Files){
        $p="$Folder/$file"
        Assert-GripPath $p
        $result[$file]=(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash
    }
    return $result
}
function Test-GripHashes([string]$Folder,[string[]]$Files,$Expected){
    $actual=Get-GripHashes $Folder $Files
    if($actual.Count -ne $Expected.Count){throw "Wrong package count under $Folder"}
    foreach($file in $Files){
        if($Expected[$file] -cne $actual[$file]){throw "Hash mismatch $Folder/$file"}
    }
}
function Test-GripFolder([string]$Folder,[string[]]$Files,$Expected){
    Test-GripHashes $Folder $Files $Expected
    if([IO.Directory]::GetFileSystemEntries($Folder).Length -ne $Files.Count){throw "Unexpected files under $Folder"}
}
function New-GripTiles {
    Add-Type -AssemblyName System.Drawing
    # Give regenerated code a unique type in a long-lived PowerShell session.
    $path="$PSScriptRoot/GripTiles.cs"
    $name="GripTiles_$((Get-FileHash -LiteralPath $path).Hash)"
    $type=Add-Type -TypeDefinition ([IO.File]::ReadAllText($path).Replace('GripTiles158',$name)) -PassThru
    $format=[Drawing.Imaging.PixelFormat]::Format24bppRgb
    $result=[ordered]@{}
    foreach($kind in 'Twill','Leather','Rubber'){
        $source=if($kind -eq 'Rubber'){'Leather'}else{$kind}
        $plate=[Drawing.Bitmap]::new("$art/$source.png")
        try{
            $region=[Drawing.Rectangle]::new(0,0,$plate.Width,$plate.Height)
            $data=$plate.LockBits($region,[Drawing.Imaging.ImageLockMode]::ReadOnly,$format)
            try{
                $src=[byte[]]::new($plate.Height*$data.Stride)
                [Runtime.InteropServices.Marshal]::Copy($data.Scan0,$src,0,$src.Length)
                $tiles=$type::Make($kind,$src,$plate.Width,$plate.Height,$data.Stride)
            } finally {$plate.UnlockBits($data)}
        } finally {$plate.Dispose()}
        $i=0
        foreach($channel in 'Grain','Normal'){
            $tile=[Drawing.Bitmap]::new(256,256,$format)
            $stream=[IO.MemoryStream]::new()
            try{
                $data=$tile.LockBits([Drawing.Rectangle]::new(0,0,256,256),[Drawing.Imaging.ImageLockMode]::WriteOnly,$format)
                try{
                    [Runtime.InteropServices.Marshal]::Copy($tiles[$i],0,$data.Scan0,$tiles[$i].Length)
                } finally {$tile.UnlockBits($data)}
                $tile.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
                $result["T_Grip158_${kind}_$channel.png"]=$stream.ToArray()
            } finally {$tile.Dispose();$stream.Dispose()}
            $i++
        }
    }
    return $result
}

$slots='Woven','Rubber','Leather','Binding','Ceramic','Titanium','Signal'
$deps=@('SK_Glove_R.uasset','SK_Glove_R_Skeleton.uasset','SK_Glove_L.uasset','SK_Glove_L_Skeleton.uasset',
    'Tactical158/SK_Glove_L158.uasset','Tactical158/T_Tactical158_Twill.uasset','Tactical158/M_Tactical158_Cloth.uasset')+
    @($slots|ForEach-Object{"M_Grip_$_.uasset";"Tactical158/MI_Tactical158_$_.uasset"})
$scripts='StageGripSurfaces.ps1','StageGripSurfaces.py','GripTiles.cs'
$sources='Twill.png','Leather.png'
$scriptHashes=Get-GripHashes $PSScriptRoot $scripts
$plates=Get-GripHashes $art $sources
$tiles=New-GripTiles
$tileHashes=[ordered]@{}
foreach($name in $tiles.Keys){
    $tileHashes[$name]=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([byte[]]$tiles[$name]))
}
if(@($tileHashes.Values|Sort-Object -Unique).Count -ne 6){throw 'Expected six distinct textures'}
if($CheckTiles){$tileHashes;return}

$stage=[IO.Path]::GetFullPath($Stage).TrimEnd([char]92)
$receipt="$stage/Receipt.json"
Assert-GripPath $receipt
if($stage -eq $game -or $stage.StartsWith($game+'\',[StringComparison]::OrdinalIgnoreCase) -or
   !(Test-Path -LiteralPath "$game/ModArena.uproject")){throw 'Require isolated staging and a valid project.'}
$packages=@('M_Grip158_Surface.uasset')+
    @($tiles.Keys|ForEach-Object {[IO.Path]::ChangeExtension($_,'uasset')})+
    @($slots|ForEach-Object {"MI_Grip158_Field_$_.uasset";"MI_Grip158_Tactical_$_.uasset"})
$sourceHashes=Get-GripHashes $live $deps
$reviewed=@{
    'SK_Glove_R.uasset'='49A7A9AC811B1A5870470553DC7217AC0F2EA078048C52722D047AC2E645FFDA'
    'SK_Glove_L.uasset'='CC9EF4C9DF13E391B5F489A46E8D5D7C41377FC66DE72EF83B180375D028D66D'
    'Tactical158/SK_Glove_L158.uasset'='D0CA924FB1759DE167D9FFF8F302C3F3BB48A89739CBE435F4CE8F944C1B7D22'
}
foreach($key in $reviewed.Keys){
    if($reviewed[$key] -cne $sourceHashes[$key]){throw "Unreviewed hand $key"}
}
if($Install){
    $record=Get-Content -LiteralPath $receipt -Raw|ConvertFrom-Json -AsHashtable
    if($record.id -cne 'GripSurfaces158' -or $record.folder -cnotmatch '^Ready-[0-9a-f]{32}\z'){throw 'Invalid grip receipt'}
} else {
    $record=[ordered]@{
        id='GripSurfaces158'
        folder="Ready-$([guid]::NewGuid().ToString('N'))"
        scripts=$scriptHashes
        source=$sourceHashes
        plates=$plates
        tiles=$tileHashes
    }
}
$ready="$stage/$($record.folder)"
$copy="$ready/Content/Rigs/Grip"
$generated="$copy/Surface158"
Assert-GripPath $generated
if(!$Install){
    $exe="$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
    if(!(Test-Path -LiteralPath $exe -PathType Leaf)){throw "Missing editor $exe"}
    $null=New-Item -ItemType Directory -Path $ready
    $null=[IO.Directory]::CreateDirectory("$copy/Tactical158")
    $null=[IO.Directory]::CreateDirectory("$ready/Tiles")
    foreach($file in $deps){[IO.File]::Copy("$live/$file","$copy/$file",$false)}
    foreach($file in $tiles.Keys){[IO.File]::WriteAllBytes("$ready/Tiles/$file",$tiles[$file])}
    $project="$ready/GripSurfaces.uproject"
    Set-Content -LiteralPath $project -Value '{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true}]}' -Encoding utf8
    $oldRoot=$env:MA_GRIP_SCRATCH
    $oldPhase=$env:MA_GRIP_PHASE
    try{
        $env:MA_GRIP_SCRATCH=$ready
        foreach($pass in 'Build','Verify'){
            $env:MA_GRIP_PHASE=$pass
            Write-Host "$pass glove materials in $ready"
            & $exe $project -run=pythonscript "-script=$PSScriptRoot/StageGripSurfaces.py" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ABSLOG=$ready/$pass.log" *> $null
            if($LASTEXITCODE -or !(Select-String -LiteralPath "$ready/$pass.log" -SimpleMatch -Quiet "GRIP SURFACES READY $pass")){throw "Check $ready/$pass.log"}
            if($pass -eq 'Build'){
                $record.packages=Get-GripHashes $generated $packages
                $record.report=(Get-FileHash -LiteralPath "$ready/Build.json").Hash
            }
        }
    } finally {$env:MA_GRIP_SCRATCH=$oldRoot;$env:MA_GRIP_PHASE=$oldPhase}
}
Test-GripHashes $PSScriptRoot $scripts $record.scripts
Test-GripHashes $art $sources $record.plates
Test-GripHashes $live $deps $record.source
Test-GripHashes $copy $deps $record.source
Test-GripFolder "$ready/Tiles" ([string[]]$tiles.Keys) $record.tiles
foreach($name in $tiles.Keys){
    if($tileHashes[$name] -cne $record.tiles[$name]){throw "Regenerated tile mismatch $name"}
}
Test-GripFolder $generated $packages $record.packages
foreach($pass in 'Build','Verify'){
    $path="$ready/$pass.json"
    Assert-GripPath $path
    if((Get-FileHash -LiteralPath $path).Hash -cne $record.report){throw "Reload mismatch $path"}
}
if(!$Install){
    $record|ConvertTo-Json -Depth 8|Set-Content -LiteralPath $receipt -Encoding utf8
    Write-Host "Verified $($packages.Count) packages. No installation. Receipt $receipt"
    return
}

# Never merge with or overwrite a different installation. Publish a complete
# directory by same-volume rename, and remove only files made by this attempt.
$dest="$live/Surface158"
Assert-GripPath $dest
if(Test-Path -LiteralPath $dest){
    Test-GripFolder $dest $packages $record.packages
    Write-Host 'Identical packages already installed.'
    return
}
$tmp="$live/.Grip-$([guid]::NewGuid().ToString('N'))"
Assert-GripPath $tmp
$null=New-Item -ItemType Directory -Path $tmp
try{
    foreach($name in $packages){[IO.File]::Copy("$generated/$name","$tmp/$name",$false)}
    Test-GripFolder $tmp $packages $record.packages
    [IO.Directory]::Move($tmp,$dest)
} finally {
    if(Test-Path -LiteralPath $tmp){
        Assert-GripPath $tmp
        foreach($name in $packages){
            if(Test-Path -LiteralPath "$tmp/$name"){Remove-Item -LiteralPath "$tmp/$name"}
        }
        [IO.Directory]::Delete($tmp,$false)
    }
}
Test-GripFolder $dest $packages $record.packages
Test-GripHashes $live $deps $record.source
Write-Host "Installed $($packages.Count) verified material packages under $dest"
